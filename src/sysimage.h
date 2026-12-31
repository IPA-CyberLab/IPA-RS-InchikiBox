// The image is an original PE view of our own service table, exposed only
// as guest memory. There is no host code pointer or native executable page.
#include "contract.h"
static const char *const module_names[SystemLimit] = {[Kernel32] = "kernel32.dll",
                                                      [User32] = "user32.dll",
                                                      [Gdi32] = "gdi32.dll",
                                                      [Imm32] = "imm32.dll",
                                                      [Advapi32] = "advapi32.dll",
                                                      [Ntdll] = "ntdll.dll",
                                                      [NtKernel] = "ntoskrnl.exe",
                                                      [KernelBase] = "kernelbase.dll",
                                                      [FileVersion] = "version.dll",
                                                      [Msimg32] = "msimg32.dll",
                                                      [Shell32] = "shell32.dll",
                                                      [Ole32] = "ole32.dll",
                                                      [Shlwapi] = "shlwapi.dll",
                                                      [Ws2] = "ws2_32.dll",
                                                      [Iphlpapi] = "iphlpapi.dll",
                                                      [Dnsapi] = "dnsapi.dll",
                                                      [Winhttp] = "winhttp.dll",
                                                      [Ibservice] = "ibservice.dll",
                                                      [Msi] = "msi.dll",
                                                      [OleAut] = "oleaut32.dll",
                                                      [Netapi32] = "netapi32.dll",
                                                      [ActiveDs] = "activeds.dll",
                                                      [Msvcrt] = "msvcrt.dll",
                                                      [Bcrypt] = "bcrypt.dll",
                                                      [BcryptPrimitives] = "bcryptprimitives.dll",
                                                      [Comctl32] = "comctl32.dll",
                                                      [Secur32] = "secur32.dll",
                                                      [Ucrt] = "ucrtbase.dll",
                                                      [Comdlg32] = "comdlg32.dll",
                                                      [Normaliz] = "normaliz.dll",
                                                      [CfgMgr32] = "cfgmgr32.dll",
                                                      [SetupApi] = "setupapi.dll",
                                                      [WtsApi32] = "wtsapi32.dll",
                                                      [ComBase] = "combase.dll"};
static int owner_of(u64 name) {
    for (unsigned i = 1; i < SystemLimit; i++)
        if (matches(name, module_names[i], 1))
            return i;
    char text[128];
    unsigned n = symbol(text, name, 1);
    if (n >= 4 && contract_prefix(text[0], text[1], text[2], text[3])) {
        int module = contract_owner(text);
        if (module < 0) {
            say("unsupported API set ");
            say(text);
            say(" ");
            fail("contract RVA", name);
        }
        return module;
    }
    return Custom;
}
#include "sysord.h"
// Custom modules and the driver kernel never use a user-mode export page.
// Only the backing storage is dense; guest addresses keep their ABI slots.
enum { SystemStorage = (SystemLimit - 2) * SystemSpan };
_Static_assert(Custom == 0 && NtKernel > 0 && NtKernel < SystemLimit, "system slots");
static u8 *system_bytes;
static unsigned system_room = SystemStorage, system_used;
static unsigned permanent[SystemLimit], references[SystemLimit];
// Each DLL has its own PE .text and .edata sections. A new entry in
// one DLL must not consume space in every other DLL. The worker keeps
// a sorted service-ID list per DLL, built once on first use. The guest
// cannot modify this index or activate a service by writing a PE table.
enum { SystemSlots = (SystemData - SystemText) / GateStride };
_Static_assert(ApiCount <= 65536 && SystemSlots <= 65536, "system export index size");
// A service has one owner and at most two aliases (Normaliz exposes
// both Kernel32 and KernelBase entries). Keep the guest offsets fixed,
// but pay the host storage cost only once across all DLLs.
enum { ExportOwners = 3, ExportCapacity = ExportOwners * ApiCount };
typedef struct {
    const u16 *ids;
    unsigned count;
} SystemExports;
static SystemExports system_exports[SystemLimit];
static u16 system_ids[ExportCapacity];
static unsigned system_id_count;
static const SystemExports *index_exports(unsigned module) {
    if (module >= SystemLimit)
        fail("invalid system DLL index", module);
    SystemExports *t = system_exports + module;
    if (t->ids)
        return t;
    unsigned start = system_id_count;
    for (unsigned id = 0; id < ApiCount; id++) {
        if (!module_exports(module, id))
            continue;
        if (system_id_count - start == SystemSlots || system_id_count == ExportCapacity)
            fail("system DLL thunk capacity", module);
        system_ids[system_id_count++] = id;
    }
    t->ids = system_ids + start;
    t->count = system_id_count - start;
    return t;
}
static unsigned export_slot(unsigned module, unsigned id) {
    const SystemExports *t = index_exports(module);
    unsigned lo = 0, hi = t->count;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (t->ids[mid] < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo >= t->count || t->ids[lo] != id)
        fail("missing system DLL entry", id);
    return lo;
}
static void enable_exports(unsigned module, int enabled) {
    const SystemExports *t = index_exports(module);
    for (unsigned i = 0; i < t->count; i++) {
        unsigned id = t->ids[i];
        if (enabled)
            imports[id] |= 1ul << module;
        else
            imports[id] &= ~(1ul << module);
    }
}
// Use the same validation for interpreted calls and indirect control
// flow checks, including DLLs that expose the same service as an alias.
static unsigned bound_service(unsigned module, u64 offset) {
    const SystemExports *t = system_exports + module;
    u64 slot = offset - SystemText;
    if (!systems[module].va || slot >= t->count * GateStride || slot % GateStride)
        return ApiCount;
    unsigned id = t->ids[slot / GateStride];
    return imports[id] & (1ul << module) ? id : ApiCount;
}
static void link_system(unsigned module, int pinned) {
    if (!module || module >= SystemLimit || module == NtKernel || driver_worker)
        fail("invalid system image", module);
    Module *m = systems + module;
    if (!m->va) {
        m->va = SYSTEM_START + module * SystemSpan;
        m->extent = SystemSpan;
        for (unsigned i = 0; i < SystemSpan / Page; i++)
            m->modes[i] = i >= SystemText / Page && i < SystemData / Page ? R | X : R;
        if (m->bytes)
            enable_exports(module, 1);
    }
    permanent[module] |= pinned;
}
static u64 bind_service(unsigned module, unsigned id) {
    if (id >= ApiCount || module >= SystemLimit || !module_exports(module, id))
        fail("invalid service export", id);
    imports[id] |= 1ul << module;
    if (id == ApiGetThreadTimes)
        thread_time_requested = 1;
    if (module == NtKernel)
        return GATE + id * GateStride;
    return systems[module].va + SystemText + export_slot(module, id) * GateStride;
}
// For ordinary import calls avoid touching all the metadata pages. Once the
// guest inspects this module, execute the actual read-only guest stub.
static int direct_service(void) {
    if (pc - SYSTEM_START >= SystemSpan * SystemLimit)
        return 0;
    unsigned module = (pc - SYSTEM_START) / SystemSpan;
    Module *m = systems + module;
    if (m->bytes)
        return 0;
    unsigned id = bound_service(module, pc - m->va);
    if (id == ApiCount)
        return 0;
    if (arm)
        reg[16] = GATE + id * GateStride;
    pc = GATE + id * GateStride;
    return 1;
}
static void system_section(u8 *section, const char *name, u32 rva, u32 size, u32 flags) {
    for (unsigned i = 0; name[i]; i++)
        section[i] = name[i];
    encode(section + 8, 4, size);
    encode(section + 12, 4, rva);
    encode(section + 16, 4, size);
    encode(section + 20, 4, rva);
    encode(section + 36, 4, flags);
}
static unsigned image_string(u8 *p, unsigned pos, const char *name) {
    do {
        if (pos >= SystemSpan)
            fail("system export strings", pos);
        p[pos++] = *name;
    } while (*name++);
    return pos;
}
static int earlier_symbol(unsigned left, unsigned right) {
    const char *a = services[left].name, *b = services[right].name;
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a < *b;
}
static void populate_system(unsigned module) {
    if (module == Custom || module == NtKernel || module >= SystemLimit)
        fail("invalid system storage slot", module);
    Module *m = systems + module;
    if (!m->va || driver_worker || !system_bytes)
        fail("inactive system image", module);
    unsigned slot = module - 1 - (module > NtKernel);
    // Most applications only call thunks and never read the export
    // pages. In compact mode build pages on first read, once per DLL.
    // The guest module number and virtual address do not change.
    if (system_room < SystemStorage) {
        if (m->bytes)
            return;
        if (system_used >= system_room / SystemSpan)
            fail("system image storage quota", module);
        slot = system_used++;
    }
    u8 *base = system_bytes + slot * SystemSpan;
    u8 *pe = base + 128, *opt = pe + 24, *dir = base + SystemData;
    encode(base, 2, 0x5a4d);
    encode(base + 60, 4, 128);
    encode(pe, 4, 0x4550);
    encode(pe + 4, 2, arm ? 0xaa64 : 0x8664);
    encode(pe + 6, 2, 2);
    encode(pe + 20, 2, 240);
    encode(pe + 22, 2, 0x2022);
    encode(opt, 2, 0x20b);
    encode(opt + 4, 4, SystemData - SystemText);
    encode(opt + 8, 4, SystemSpan - SystemData);
    encode(opt + 20, 4, SystemText);
    encode(opt + 24, 8, m->va);
    encode(opt + 32, 4, Page);
    encode(opt + 36, 4, 512);
    encode(opt + 40, 2, 6);
    encode(opt + 48, 2, 6);
    encode(opt + 56, 4, SystemSpan);
    encode(opt + 60, 4, Page);
    encode(opt + 68, 2, 3);
    encode(opt + 108, 4, 16);
    encode(opt + 112, 4, SystemData);
    system_section(opt + 240, ".text", SystemText, SystemData - SystemText, 0x60000020);
    system_section(opt + 280, ".edata", SystemData, SystemSpan - SystemData, 0x40000040);

    // Ordinals follow declaration order within this module. The name pointer
    // table has its own lexicographic order, as required by PE/COFF.
    const SystemExports *t = index_exports(module);
    const u16 *ids = t->ids;
    u16 order[SystemSlots];
    unsigned count = t->count, span = 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned id = ids[i];
        unsigned number = sparse_exports(module) ? service_number(id) : i + 1;
        if (!number)
            fail("missing system export number", id);
        if (number > span)
            span = number;
        unsigned j = i;
        while (j && earlier_symbol(id, ids[order[j - 1]])) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = i;
    }
    unsigned eat = SystemData + 40, names = eat + 4 * span, ords = names + 4 * count;
    unsigned pos = ords + 2 * count;
    if (pos >= SystemSpan)
        fail("system export arrays", module);
    // Sparse EAT holes must be zero, including on a subsequent load.
    memset(base + eat, 0, 4 * span);
    encode(dir + 12, 4, pos);
    pos = image_string(base, pos, module_names[module]);
    encode(dir + 16, 4, 1);
    encode(dir + 20, 4, span);
    encode(dir + 24, 4, count);
    encode(dir + 28, 4, eat);
    encode(dir + 32, 4, names);
    encode(dir + 36, 4, ords);
    for (unsigned i = 0; i < count; i++) {
        unsigned id = ids[order[i]], start = SystemText + order[i] * GateStride;
        unsigned slot = sparse_exports(module) ? service_number(id) - 1 : order[i];
        encode(base + eat + 4 * slot, 4, start);
        encode(base + names + 4 * i, 4, pos);
        encode(base + ords + 2 * i, 2, slot);
        pos = image_string(base, pos, services[id].name);
        // ARM64 LDR X16, #8 / BR X16, or AMD64 JMP [RIP+2] / INT3 / INT3.
        encode(base + start, 8, arm ? 0xd61f020058000050ul : 0xcccc0000000225fful);
        encode(base + start + 8, 8, GATE + id * GateStride);
    }
    encode(opt + 116, 4, pos - SystemData);
    m->dir[0] = SystemData;
    m->size[0] = pos - SystemData;
    m->bytes = base;
    enable_exports(module, 1);
}
