#include "guestnames.h"
// Work with virtual paths only. Index zero is the current executable, then
// our system modules, then the application's explicitly approved DLLs.
static unsigned executable_refs;
static int reserved_action_library;
static Module *module_image(unsigned index) {
    if (index >= SystemLimit)
        return &libraries[index - SystemLimit];
    return index ? systems + index : &exe;
}
static unsigned *dynamic_refs(unsigned index) {
    if (index >= SystemLimit)
        return &tables[index - SystemLimit].pins;
    return index ? references + index : &executable_refs;
}
static const GuestImage *module_path(unsigned index, GuestImage *scratch) {
    unsigned slot = process_slot();
    if (!index)
        return image_paths + slot;
    if (index >= SystemLimit)
        return library_paths[slot] + (index - SystemLimit);
    const u16 prefix[] = GUEST_SYSTEM u"\\";
    unsigned pos = 0;
    for (; prefix[pos]; pos++)
        scratch->path[pos] = prefix[pos];
    scratch->name = pos;
    for (const char *text = module_names[index]; *text; text++) {
        if (pos == ImageUnits - 1)
            fail("long system name", index);
        scratch->path[pos++] = *text;
    }
    scratch->path[pos] = 0;
    scratch->length = pos;
    return scratch;
}
static int path_matches(const GuestImage *image, const u16 *name, unsigned n, unsigned start) {
    if (n > image->length - start)
        return 0;
    for (unsigned i = 0; i < n; i++)
        if (fold_path(name[i]) != fold_path(image->path[start + i]))
            return 0;
    unsigned end = start + n;
    if (end == image->length)
        return 1;
    if (image->length - end != 4)
        return 0;
    for (unsigned i = 0; i < 4; i++)
        if (fold_path(image->path[end + i]) != (unsigned)".dll"[i])
            return 0;
    return 1;
}
static int module_name(u64 address, int wide, u16 *name, unsigned *n) {
    for (unsigned i = 0; i < ImageUnits; i++) {
        u32 c = load(address, wide ? 2 : 1);
        if (!c) {
            *n = i;
            return i != 0;
        }
        address += wide ? 2 : 1;
        if (!wide && c >= 0x80) {
            u8 raw[2] = {c};
            unsigned used;
            c = decode_sjis(raw, 1, &used);
            if (c == ~0u) {
                raw[1] = load(address++, 1);
                c = decode_sjis(raw, 2, &used);
                if (c == ~0u)
                    return 0;
            }
        }
        name[i] = c;
    }
    return 0;
}
static int application_folder(const GuestImage *library) {
    const GuestImage *process = image_paths + process_slot();
    if (library->name != process->name)
        return 0;
    for (unsigned i = 0; i < process->name; ++i)
        if (fold_path(process->path[i]) != fold_path(library->path[i]))
            return 0;
    return 1;
}
_Static_assert(sizeof lookup_issues / sizeof lookup_issues[0] == ThreadLimit, "thread lookups");
// A failed optional lookup is normal. Keep it silent unless the same
// thread later terminates on a null instruction fetch.
static const char *public_library(const u16 *name, unsigned n) {
    static const char *const known[] = {
        "winmm.dll", "psapi.dll", "userenv.dll", "crypt32.dll", "wsock32.dll",
        "secur32.dll", "combase.dll", "wininet.dll", "setupapi.dll", "cfgmgr32.dll",
        "version.dll", "dbghelp.dll", "powrprof.dll", "ucrtbase.dll", "wintrust.dll"};
    const u16 prefix[] = GUEST_SYSTEM u"\\";
    unsigned len = sizeof prefix / sizeof *prefix - 1;
    if (n > len) {
        unsigned i = 0;
        while (i < len && fold_path(name[i]) == fold_path(prefix[i]))
            i++;
        if (i == len) {
            name += len;
            n -= len;
        }
    }
    for (unsigned i = 0; i < sizeof known / sizeof known[0]; ++i) {
        const char *lib = known[i];
        unsigned j = 0;
        while (j < n && lib[j] && fold_path(name[j]) == (u8)lib[j])
            ++j;
        if (j == n && (!lib[j] || same_ascii(lib + j, ".dll")))
            return lib;
    }
    return "other";
}
static const char *public_export(const char *name) {
    // Only names already in the API table or explicit public Windows
    // interfaces. A private symbol cannot become part of a diagnostic.
    static const char *const known[] = {
        "SetThreadStackGuarantee", "GetThreadDescription", "SetThreadDescription",
        "SetDefaultDllDirectories", "AddDllDirectory", "SetFileCompletionNotificationModes",
        "SetProcessPriorityBoost", "GetSystemTimeAdjustment", "GetSystemTimeAdjustmentPrecise",
        "GetSystemCpuSetInformation", "GetProcessDefaultCpuSets", "GetThreadSelectedCpuSets",
        "GetCurrentProcessorNumberEx", "GetConsoleProcessList", "GetSystemWindowsDirectoryW",
        "GetThreadTimes", "GetProcessTimes", "QueryThreadCycleTime",
        "SetThreadInformation", "SetProcessInformation", "GetProcessInformation",
        "NtCreateWaitCompletionPacket", "NtAssociateWaitCompletionPacket",
        "NtCancelWaitCompletionPacket", "NtSetTimerResolution", "NtQueryTimerResolution",
        "NtDelayExecution", "NtQuerySystemInformation", "NtQueryInformationThread",
        "NtQueryInformationProcess", "NtSetInformationThread", "NtQueryPerformanceCounter",
        "RtlAddFunctionTable", "RtlDeleteFunctionTable", "RtlGetNtVersionNumbers",
        "RtlDllShutdownInProgress", "RtlAddVectoredExceptionHandler", "RtlAddVectoredContinueHandler",
        "RtlGetCurrentProcessorNumber", "RtlGenRandom", "SystemFunction036",
        "NtRemoveIoCompletion", "NtNotifyChangeMultipleKeys", "NtQueryMultipleValueKey",
        "NtQueryObject", "NtRenameKey", "NtSetInformationKey", "RtlConvertSidToUnicodeString",
        "RtlFreeOemString", "RtlUnicodeStringToOemString", "RtlIsNameLegalDOS8Dot3",
        "RtlLocalTimeToSystemTime", "RtlTimeToSecondsSince1970", "RtlUnicodeToMultiByteSize",
        "RtlUniform", "RtlRestoreContext", "RtlQueryPerformanceCounter", "RtlQueryPerformanceFrequency",
        "RtlWaitOnAddress", "RtlWakeAddressSingle", "RtlWakeAddressAll", "RtlGetCurrentPeb",
        "RtlGetCurrentProcessorNumberEx", "RtlRemoveVectoredExceptionHandler",
        "RtlRemoveVectoredContinueHandler", "RtlSetUnhandledExceptionFilter",
        "NtWaitForAlertByThreadId", "NtAlertThreadByThreadId", "NtWaitForKeyedEvent",
        "NtReleaseKeyedEvent", "NtCreateKeyedEvent", "NtCreateTimer", "NtCreateTimer2",
        "NtSetTimer", "NtSetTimer2", "NtCancelTimer", "NtCancelTimer2", "NtQueryTimer",
        "NtCreateIoCompletion", "NtSetIoCompletion", "NtRemoveIoCompletionEx", "NtYieldExecution",
        "NtSuspendThread", "NtResumeThread", "NtOpenThread", "NtGetContextThread",
        "NtSetContextThread", "NtQueryVirtualMemory", "NtProtectVirtualMemory", "NtReadVirtualMemory",
        "NtWriteVirtualMemory", "NtAllocateVirtualMemoryEx", "NtFreeVirtualMemory", "NtMapViewOfSectionEx",
        "NtQueueApcThread", "NtTestAlert", "LdrLoadDll", "LdrGetProcedureAddress",
        "LdrGetDllHandle", "LdrUnloadDll", "LdrRegisterDllNotification", "LdrUnregisterDllNotification",
        "RtlGetLastWin32Error", "RtlSetLastWin32Error", "RtlNtStatusToDosErrorNoTeb",
        "RtlGetCurrentDirectory_U", "RtlGetFullPathName_U", "RtlDosPathNameToNtPathName_U",
        "RtlDosPathNameToNtPathName_U_WithStatus", "RtlIsEcCode", "RtlGetEnabledExtendedFeatures",
        "RtlGetNativeSystemInformation", "RtlGetDeviceFamilyInfoEnum", "RtlGetSystemTimePrecise",
        "RtlGetThreadErrorMode", "RtlSetThreadErrorMode", "RtlGetNtGlobalFlags",
        "RtlAddGrowableFunctionTable", "RtlGrowFunctionTable", "RtlDeleteGrowableFunctionTable",
        "RtlVirtualUnwind2", "RtlPcToFileHeader", "RtlRaiseException", "RtlRaiseStatus",
        "RtlRandom", "RtlRandomEx", "RtlGetCompressionWorkSpaceSize", "RtlDecompressBuffer",
        "RtlInitializeCriticalSection", "RtlEnterCriticalSection", "RtlLeaveCriticalSection",
        "RtlAcquireSRWLockExclusive", "RtlReleaseSRWLockExclusive", "RtlTryAcquireSRWLockExclusive",
        "timeBeginPeriod", "timeEndPeriod", "timeGetTime"};
    for (unsigned i = 0; i < ApiCount; ++i)
        if (same_ascii(name, services[i].name))
            return services[i].name;
    for (unsigned i = 0; i < sizeof known / sizeof known[0]; ++i)
        if (same_ascii(name, known[i]))
            return known[i];
    return "other";
}
static int by_module_name(u64 address, int wide, int loading, unsigned search) {
    if (!address)
        return loading ? -1 : 0;
    u16 name[ImageUnits];
    unsigned n;
    if (!module_name(address, wide, name, &n))
        return -1;
    if (n >= 4 && contract_prefix(name[0], name[1], name[2], name[3])) {
        char key[128];
        if (n >= sizeof key)
            return -1;
        for (unsigned j = 0; j < n; ++j) {
            if (name[j] > 127)
                return -1;
            key[j] = name[j];
        }
        key[n] = 0;
        int host = contract_owner(key);
        if (host < 0 || (!loading && !systems[host].va))
            return -1;
        return host;
    }
    int system_only = search == 0x800;
    for (unsigned i = loading ? 1 : 0; i < SystemLimit + (system_only ? 0 : library_count); i++) {
        if (i == NtKernel || (!loading && !module_image(i)->va))
            continue;
        GuestImage scratch;
        const GuestImage *path = module_path(i, &scratch);
        if (search & 0x200) {
            if (i >= SystemLimit && !application_folder(path))
                continue;
            if (i < SystemLimit && search == 0x200 && !systems[i].va)
                continue;
        }
        if (path_matches(path, name, n, path->name) || path_matches(path, name, n, 0))
            return i;
    }
    if (loading)
        lookup_issues[running].library = public_library(name, n);
    return -1;
}
static int by_module_address(u64 address, int exact_base) {
    Module *m = module_at(address);
    if (!m || (exact_base && m->va != address) || !image_mode(m, (address - m->va) / Page))
        return -1;
    for (unsigned i = 0; i < SystemLimit + library_count; i++)
        if (module_image(i) == m)
            return i;
    return -1;
}
// Process metadata is scoped to the worker or one of its launched processes.
// Do not open procfs or use names, PIDs or object counts from Linux.
static const GuestImage *process_image_path(u64 handle, int need_dos) {
    if (handle == ~0ul)
        return image_paths + process_slot();
    Message m = {.op = ProcessInfo, .a = QueryProcessId, .value = handle};
    if (!rpc(&m))
        return 0;
    unsigned slot = 0;
    while (slot < clients && m.b != guest_pid(slot))
        ++slot;
    if (slot >= clients || (slot != process_slot() && (!child_mode || process_slot() || !slot)))
        fail("invalid process query reply", m.b);
    if (need_dos && m.c) {
        error(31);
        return 0;
    }
    return image_paths + slot;
}
static u64 copy_image_name(const GuestImage *image, const u64 *a, int wide, int basename) {
    u32 capacity = a[2];
    if (!capacity)
        return error(122);
    if (!a[1])
        return error(87);
    unsigned start = basename ? image->name : 0;
    unsigned length = image->length - start, unit = wide ? 2 : 1;
    u8 ansi[2 * ImageUnits];
    if (!wide) {
        length = 0;
        for (unsigned i = start; i < image->length; i++) {
            unsigned used = encode_sjis(image->path[i], ansi + length);
            if (!used)
                return error(1113);
            length += used;
        }
    }
    unsigned n = capacity <= length ? capacity - 1 : length;
    u8 *out = access_at(a[1], (n + 1) * unit, W);
    memcpy(out, wide ? (const u8 *)(image->path + start) : ansi, n * unit);
    encode(out + n * unit, unit, 0);
    if (capacity <= length) {
        last_error = 122;
        return capacity;
    }
    return n;
}
static u64 module_filename(const u64 *a, int wide, int basename) {
    int index = a[0] ? by_module_address(a[0], 1) : 0;
    if (index < 0)
        return error(126);
    GuestImage scratch;
    return copy_image_name(module_path(index, &scratch), a, wide, basename);
}
static u64 proc_address(unsigned index, u64 value) {
    if (!value)
        return error(87);
    char name[128];
    if (value >= 65536)
        for (unsigned i = 0;; i++) {
            if (i >= sizeof name)
                return error(127);
            name[i] = load(value + i, 1);
            if (!name[i])
                break;
        }
    if (index >= SystemLimit) {
        ExportTable *t = tables + index - SystemLimit;
        Export *entry = value < 65536 ? ordinal_export(t, value) : named_export(t, name);
        if (entry && entry->address)
            return entry->address;
        // An empty EAT slot in a PE is also a missing ordinal. Never
        // substitute the module base for a zero export RVA.
        return error(value < 65536 ? 182 : 127);
    }
    if (index && index != NtKernel) {
        if (sparse_exports(index) && value < 65536) {
            unsigned id = numbered_service(index, value);
            if (id != ApiCount)
                return bind_service(index, id);
            // A hole in a partial table is distinct from an ordinal
            // above the table. Never turn a hole into callable code.
            for (unsigned i = 0; i < ApiCount; i++)
                if (module_exports(index, i) && service_number(i) > value)
                    return error(127);
            return error(182);
        }
        unsigned ordinal = 0;
        for (unsigned i = 0; i < ApiCount; i++) {
            if (!module_exports(index, i))
                continue;
            ordinal++;
            if (value < 65536 ? ordinal == value : same_ascii(services[i].name, name))
                return bind_service(index, i);
        }
        if (value >= 65536) {
            LookupIssue *issue = lookup_issues + running;
            issue->owner = module_names[index];
            issue->symbol = public_export(name);
            if (!issue->first_owner) {
                issue->first_owner = issue->owner;
                issue->first_symbol = issue->symbol;
            }
        }
    }
    return error(value < 65536 ? 182 : 127);
}
#include "loaderlist.h"
#include "dynamic.h"
static u64 module_api(unsigned id, const u64 *a) {
    if (id == ApiGetModuleFileNameW || id == ApiGetModuleFileNameA)
        return module_filename(a, id == ApiGetModuleFileNameW, 0);
    if (id == ApiFreeLibrary || id == ApiGetProcAddress) {
        int index = by_module_address(a[0], 1);
        if (index < 0)
            return error(6);
        if (id == ApiGetProcAddress)
            return proc_address(index, a[1]);
        if (reserved_action_library && index >= SystemLimit)
            return error(5);
        unsigned *refs = dynamic_refs(index);
        if (in_callback)
            return error(50);
        if (!*refs)
            return error(6);
        if (!--*refs && index > 0) {
            if (index < SystemLimit)
                sync_imports();
            else if (tables[index - SystemLimit].deferred_base)
                release_unused(attached);
        }
        return 1;
    }

    int get_ex = id == ApiGetModuleHandleExW || id == ApiGetModuleHandleExA;
    int load_ex = id == ApiLoadLibraryExW || id == ApiLoadLibraryExA;
    int loading = load_ex || id == ApiLoadLibraryW || id == ApiLoadLibraryA;
    int wide = id == ApiGetModuleHandleExW || id == ApiGetModuleHandleW ||
               id == ApiLoadLibraryExW || id == ApiLoadLibraryW;
    if (!loading && !get_ex && id != ApiGetModuleHandleW && id != ApiGetModuleHandleA)
        fail("unsupported module operation", id);
    u32 flags = get_ex ? a[0] : 0;
    if (get_ex && (!a[2] || flags > 7 || (flags & 3) == 3))
        return error(87);
    if (load_ex && (a[1] || ((u32)a[2] & ~0xa00u)))
        return error(a[1] ? 87 : 50);
    int index = flags & 4 ? by_module_address(a[1], 0)
                          : by_module_name(a[get_ex], wide, loading, load_ex ? (u32)a[2] : 0);
    if (index < 0) {
        if (get_ex)
            save(a[2], 8, 0);
        return error(126);
    }
    if (loading || (get_ex && !(flags & 2))) {
        if (reserved_action_library && index >= SystemLimit)
            return error(5);
        unsigned *refs = dynamic_refs(index);
        if (in_callback)
            return error(50);
        if (*refs == 0xffff)
            return error(8);
        if (index > 0 && index < SystemLimit) {
            int fresh = !systems[index].va;
            link_system(index, flags & 1);
            if (fresh)
                add_loaded(index);
        } else if (index >= SystemLimit) {
            unsigned n = index - SystemLimit;
            if (!libraries[n].va && !activate_library(n))
                return 0;
            tables[n].fixed |= flags & 1;
        }
        (*refs)++;
    }
    u64 base = module_image(index)->va;
    if (!get_ex)
        return base;
    save(a[2], 8, base);
    return 1;
}
