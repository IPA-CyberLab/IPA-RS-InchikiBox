// The interpreter schedules one guest CPU per process. Expose its guest
// machine and guest address ranges, never the Linux host topology or PID.
// Both supported profiles run their PE32+ directly in the guest namespace.
#include "processor.h"
enum { GuestCpus = 1, GuestGroups = 1, ProcessMachineType = 9 };
static u32 guest_machine(void) {
    return arm ? 0xaa64 : 0x8664;
}
static u64 guest_affinity(void) {
    return (1ul << GuestCpus) - 1;
}
#include "topology.h"
static void system_info(u64 out) {
    u8 *p = access_at(out, 48, W);
    memset(p, 0, 48);
    encode(p, 2, arm ? 12 : 9);
    encode(p + 4, 4, Page);
    encode(p + 8, 8, Granularity);
    encode(p + 16, 8, USER_END - 1);
    encode(p + 24, 8, guest_affinity());
    encode(p + 32, 4, GuestCpus);
    encode(p + 36, 4, arm ? 0 : 8664);
    encode(p + 40, 4, Granularity);
    encode(p + 44, 2, arm ? GuestArmLevel : GuestX64Level);
}
static u32 query_self(const u64 *a) {
    u32 kind = a[1];
    if (kind != 0 && kind != 26)
        return NtUnsupported;
    u32 size = kind ? 8 : 48;
    if ((u32)a[3] != size)
        return NtShort;
    if (a[0] != ~0ul)
        return NtBadHandle;
    if (!a[2])
        return NtFault;
    if (a[4])
        access_at(a[4], 4, W);
    u8 *p = access_at(a[2], size, W);
    memset(p, 0, size);
    // ProcessWow64Information returns a null 32-bit environment pointer.
    if (!kind) {
        encode(p, 4, 259);
        encode(p + 8, 8, PEB);
        encode(p + 16, 8, guest_affinity());
        encode(p + 24, 4, 8); // normal base priority
        encode(p + 32, 8, process_id);
        if (child_mode && process_slot())
            encode(p + 40, 8, guest_pid(0));
    }
    if (a[4])
        save(a[4], 4, size);
    return 0;
}
// The dispatch record and context need room in addition to the requested
// handler stack. The protecting guest page supplies that overhead.
static int fits_stack_guarantee(unsigned bytes) {
    u64 top = stack_top(running), sp = reg[arm ? 31 : 4];
    unsigned available = stack_capacity(running);
    return sp <= top && bytes <= available && bytes + Page < available &&
           top - sp < available - bytes - Page;
}
static u64 set_stack_guarantee(u64 out) {
    if (!out)
        return error(87);
    StackGuarantee *g = guarantees + running;
    u32 wanted = load(out, 4), before = g->bytes;
    u64 sp = reg[arm ? 31 : 4];
    if (sp < stack_floor(running) || sp > stack_top(running))
        return error(50);
    // The in/out parameter receives the old guarantee even when
    // Windows rejects an oversized request with ERROR_INVALID_PARAMETER.
    save(out, 4, before);
    if (wanted <= before)
        return 1;
    // An active handler already occupies the reserve. It may query the
    // old value but cannot move the guard until the stack has unwound.
    if (g->tripped)
        return error(50);
    if (wanted > stack_capacity(running))
        return error(87);
    unsigned next = (wanted + Page - 1) & ~(Page - 1u);
    if (next < 2 * Page)
        next = 2 * Page;
    if (!fits_stack_guarantee(next))
        return error(87);
    g->bytes = next;
    refresh_stack_limit(running);
    return 1;
}
static u64 platform_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiGetLogicalProcessorInformation:
    case ApiGetLogicalProcessorInformationEx:
    case ApiGetProcessGroupAffinity:
    case ApiGetThreadGroupAffinity:
    case ApiGetNumaHighestNodeNumber:
    case ApiGetNumaNodeProcessorMask:
    case ApiGetNumaNodeProcessorMaskEx:
    case ApiGetNumaNodeProcessorMask2:
    case ApiGetNumaProcessorNode:
    case ApiGetNumaProcessorNodeEx:
        return topology_api(id, a);
    case ApiRtlGetCurrentPeb:
        // The worker owns the virtual process. Return its current
        // thread's guest TEB pointer field without host dereferencing.
        return load(TEB + 0x60, 8);
    case ApiNtQueryInformationProcess:
        return query_self(a);
    case ApiIsProcessorFeaturePresent:
        return processor_feature((u32)a[0]);
    case ApiGetSystemInfo:
    case ApiGetNativeSystemInfo:
        system_info(a[0]);
        return 0;
    case ApiGetCurrentThread:
        return ~1ul;
    case ApiSetThreadStackGuarantee:
        return set_stack_guarantee(a[0]);
    case ApiGetCurrentThreadStackLimits:
        access_at(a[0], 8, W);
        access_at(a[1], 8, W);
        save(a[0], 8, stack_allocation(running));
        save(a[1], 8, stack_top(running));
        return 0;
    case ApiRtlGetCurrentProcessorNumber:
    case ApiGetCurrentProcessorNumber:
        return running % GuestCpus;
    case ApiRtlGetCurrentProcessorNumberEx:
    case ApiGetCurrentProcessorNumberEx:
        save(a[0], 4, (running % GuestCpus) << 16);
        return 0;
    case ApiGetActiveProcessorGroupCount:
    case ApiGetMaximumProcessorGroupCount:
        return GuestGroups;
    case ApiGetActiveProcessorCount:
    case ApiGetMaximumProcessorCount:
        if ((u16)a[0] == 65535)
            return GuestCpus * GuestGroups;
        if ((u16)a[0] >= GuestGroups)
            return error(87);
        return GuestCpus;
    case ApiGetMachineTypeAttributes:
        if (!a[1])
            return 0x80070057u;
        if ((u16)a[0] != guest_machine())
            return 0x80070032u;
        save(a[1], 4, 3); // UserEnabled | KernelEnabled in the guest model
        return 0;
    default:
        break;
    }
    // The two WOW64 predicates also accept a null process on both
    // reference machines. Do not extend this to other handle operations.
    int local_query = !a[0] && (id == ApiIsWow64Process || id == ApiIsWow64Process2);
    if (a[0] != ~0ul && !local_query)
        return error(InvalidHandle);
    if (id == ApiGetProcessInformation) {
        if ((u32)a[1] != ProcessMachineType)
            return error(50);
        if ((u32)a[3] != 8)
            return error(24);
        if (!a[2])
            return error(87);
        save(a[2], 8, guest_machine() | (3ul << 32));
        return 1;
    }
    if (!a[1])
        return error(87);
    if (id == ApiGetProcessAffinityMask) {
        if (!a[2])
            return error(87);
        access_at(a[1], 8, W);
        access_at(a[2], 8, W);
        save(a[1], 8, guest_affinity());
        save(a[2], 8, guest_affinity());
        return 1;
    }
    if (id == ApiIsWow64Process) {
        save(a[1], 4, 0);
        return 1;
    }
    if (id == ApiIsWow64Process2) {
        if (a[2])
            access_at(a[2], 2, W);
        save(a[1], 2, 0);
        if (a[2])
            save(a[2], 2, guest_machine());
        return 1;
    }
    fail("unknown platform API", id);
}
