// Drive the real scheduler state transitions without depending on wall time.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 n) {
    say(s);
    hex(n);
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/ipc.h"
#include "../src/view.h"
#include "../src/flags.h"
#include "../src/context.h"
#include "../src/unwind.h"
#include "../src/pe.h"
#include "../src/thread.h"
#include "../src/nls.h"
#include "../src/modules.h"
#include "../src/versioninfo.h"
#include "../src/virtual.h"
#include "../src/platform.h"
#include "../src/x64.h"
#include "../src/arm.h"
#define API(f, ...) module_api(Api##f, (u64[]){__VA_ARGS__, 0, 0, 0})
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static u8 storage[SystemLimit * SystemSpan];

static void check_table(unsigned index) {
    link_system(index, 1);
    Module *m = systems + index;
    u64 base = m->va;
    CHECK(!m->bytes && module_at(base) == m);
    CHECK(query_pages(base + SystemData, STACK, 48) == 48 && load(STACK + 36, 4) == 2);
    CHECK(query_pages(base + SystemText, STACK, 48) == 48 && load(STACK + 36, 4) == 32);
    CHECK(load(STACK + 8, 8) == base && load(STACK + 40, 4) == ImageState);
    CHECK(!m->bytes);
    for (unsigned i = 0; i < ApiCount; i++)
        if (services[i].module == index) {
            imports[i] = 1;
            pc = service_address(i);
            CHECK(direct_service() && pc == GATE + i * GateStride);
            pc = service_address(i) + 1;
            CHECK(!direct_service());
        }
    CHECK(load(base, 2) == 0x5a4d);
    u64 pe = base + load(base + 60, 4);
    CHECK(load(pe + 4, 2) == (arm ? 0xaa64u : 0x8664u));
    u64 dir = base + load(pe + 24 + 112, 4);
    CHECK(dir == base + SystemData && m->bytes);
    unsigned count = load(dir + 24, 4);
    u64 targets = base + load(dir + 28, 4);
    u64 names = base + load(dir + 32, 4);
    u64 ordinals = base + load(dir + 36, 4);
    unsigned expected = 0;
    for (unsigned i = 0; i < ApiCount; i++)
        expected += services[i].module == index;
    CHECK(count && count == expected && load(dir + 20, 4) == count);
    unsigned previous = 0;
    for (unsigned i = 0; i < count; i++) {
        u64 name = base + load(names + 4 * i, 4);
        u32 ordinal = load(ordinals + 2 * i, 2);
        CHECK(ordinal < count);
        u64 proc = base + load(targets + 4 * ordinal, 4);
        CHECK(API(GetProcAddress, base, name) == proc);
        CHECK(API(GetProcAddress, base, ordinal + 1) == proc);
        CHECK(proc >= base + SystemText && proc < base + SystemData);
        unsigned id = (proc - base - SystemText) / GateStride;
        CHECK(id < ApiCount && (!i || earlier_symbol(previous, id)));
        previous = id;
        pc = proc;
        CHECK(!direct_service());
        if (arm) {
            step_arm();
            step_arm();
        } else
            step_x64();
        CHECK(pc == GATE + id * GateStride && imports[id]);
    }
    CHECK(!API(GetProcAddress, base, count + 1) && last_error == 127);
    CHECK(!API(GetProcAddress, base, 0) && last_error == 127);
    handler_count = 1;
    for (unsigned off = 0; off < SystemSpan; off += Page) {
        CHECK(!cpu_access(base + off, 1, W) && pending_trap == GuestAccess);
        pending_trap = 0;
        if (off < SystemText || off >= SystemData) {
            CHECK(!cpu_access(base + off, 1, X) && pending_trap == GuestAccess);
            pending_trap = 0;
        }
    }
    CHECK(!cpu_access(base + SystemSpan - 1, 2, R) && pending_trap == GuestAccess);
    pending_trap = 0;
    handler_count = 0;
}
static u8 list_memory[LoaderSpan];
#define INSPECT(f, ...) inspect_module(ApiK32##f, (u64[]){__VA_ARGS__, 0, 0, 0, 0})
static void check_list(unsigned expected) {
    u64 head = load(PEB + 24, 8) + 32;
    u64 before = head, output = STACK + 64, size = STACK + 256;
    CHECK(INSPECT(EnumProcessModules, ~0ul, 0, 0, size));
    CHECK(load(size, 4) == expected * 8);
    CHECK(INSPECT(EnumProcessModulesEx, ~0ul, output, 192, size, 2));
    CHECK(load(size, 4) == expected * 8);
    for (unsigned i = 0; i < expected; i++) {
        u64 p = load(before, 8);
        CHECK(p != head && load(p + 8, 8) == before);
        CHECK(load(p + 32, 8) == load(output + i * 8, 8));
        before = p;
    }
    CHECK(load(before, 8) == head && load(head + 8, 8) == before);
    CHECK(INSPECT(EnumProcessModulesEx, ~0ul, output, 192, size, 1) && !load(size, 4));
    CHECK(!INSPECT(EnumProcessModules, 1, output, 192, size) && last_error == 6);
    CHECK(!INSPECT(GetModuleInformation, ~0ul, exe.va, output, 23) && last_error == 122);
    CHECK(INSPECT(GetModuleBaseNameA, ~0ul, exe.va, output, 16) == 8);
    CHECK(load(output, 4) == 0x7b96fa93u);
    // Even a corrupt next pointer cannot steer the trusted enumeration.
    save(head, 8, ~0ul);
    CHECK(INSPECT(EnumProcessModules, ~0ul, output, 8, size));
    CHECK(load(output, 8) == exe.va && load(size, 4) == expected * 8);
}
static void lifetimes(void) {
    // ANSI APIs on the Japanese profile use CP932 with two-byte characters.
    image_paths[0] = (GuestImage){
        .path = {'C', ':', '\\', 0x65e5, 0x672c, '.', 'e', 'x', 'e'}, .name = 3, .length = 9};
    exe.va = 0x140000000ul;
    exe.modes[0] = R;
    link_system(Ntdll, 1);
    link_system(Kernel32, 1);
    loaded_count = 0;
    init_loader_list(list_memory);
    check_list(3);
    CHECK(API(GetModuleFileNameA, 0, STACK, 24) == 11);
    CHECK(load(STACK + 3, 4) == 0x7b96fa93u);
    CHECK(API(GetModuleHandleA, STACK) == exe.va);
    CHECK(API(GetModuleHandleA, STACK + 3) == exe.va);
    CHECK(!API(GetModuleHandleA, STACK + 1) && last_error == 126);
    memcpy(stack, "ntoskrnl.exe", 13);
    CHECK(!API(LoadLibraryA, STACK) && last_error == 126);
    memcpy(stack, "user32.dll", 11);
    CHECK(!API(GetModuleHandleA, STACK) && last_error == 126);
    CHECK(!API(LoadLibraryExA, STACK, 0, 2) && last_error == 50);
    CHECK(!API(LoadLibraryExA, STACK, 1, 0) && last_error == 87);
    u64 base = API(LoadLibraryExA, STACK, 0, 0x800);
    CHECK(base && load(base, 2) == 0x5a4d && imports[ApiIsWindow]);
    check_list(4);
    CHECK(!API(GetModuleHandleExA, 3, STACK, STACK + 32) && last_error == 87);
    CHECK(API(GetModuleHandleExA, 6, base + Page, STACK + 32));
    CHECK(load(STACK + 32, 8) == base && references[User32] == 1);
    CHECK(API(FreeLibrary, base) && !module_at(base) && !imports[ApiIsWindow]);
    check_list(3);
    CHECK(!API(GetProcAddress, base, 1) && last_error == 6);
    CHECK(!API(FreeLibrary, base) && last_error == 6);
    CHECK(API(LoadLibraryA, STACK) == base && imports[ApiIsWindow]);
    CHECK(API(GetModuleHandleExA, 1, STACK, STACK + 32));
    CHECK(API(FreeLibrary, base) && API(FreeLibrary, base));
    CHECK(API(GetModuleHandleA, STACK) == base);
    CHECK(!API(GetModuleHandleExA, 4, LOADER_DATA, STACK + 32) && last_error == 126);
    CHECK(!load(STACK + 32, 8));
}
#define PLATFORM(f, ...) platform_api(Api##f, (u64[]){__VA_ARGS__})
static void system_profile(void) {
    process_id = guest_pid(1);
    child_mode = 1;
    u64 parent = guest_pid(0);
    u32 native = arm ? 0xaa64 : 0x8664;
    for (unsigned i = 0; i < ThreadLimit; i++) {
        running = i;
        CHECK(PLATFORM(GetCurrentThread, 0) == ~1ul);
        CHECK(schedule_api(ApiGetThreadId, (u64[]){~1ul}) == thread_id(i));
        CHECK(schedule_api(ApiGetExitCodeThread, (u64[]){~1ul, STACK}) && load(STACK, 4) == 259);
        PLATFORM(GetCurrentThreadStackLimits, STACK, STACK + 8);
        CHECK(load(STACK, 8) == STACK_AT(i) && load(STACK + 8, 8) == STACK_AT(i) + StackSize);
    }
    running = 0;
    last_error = 33;
    CHECK(!PLATFORM(NtQueryInformationProcess, ~0ul, 0, STACK, 48, STACK + 64));
    CHECK(load(STACK + 8, 8) == PEB && load(STACK + 32, 8) == process_id &&
          load(STACK + 40, 8) == parent);
    CHECK(load(STACK + 64, 4) == 48 && last_error == 33);
    CHECK(PLATFORM(NtQueryInformationProcess, ~0ul, 6, STACK, 48, 0) == NtUnsupported);
    CHECK(PLATFORM(NtQueryInformationProcess, ~0ul, 26, 0, 8, 0) == NtFault);
    CHECK(PLATFORM(NtQueryInformationProcess, ~0ul, 0, STACK, 47, 0) == NtShort);
    CHECK(PLATFORM(NtQueryInformationProcess, 5, 0, STACK, 48, 0) == NtBadHandle);
    CHECK(last_error == 33);
    CHECK(!PLATFORM(GetProcessInformation, ~0ul, 9, STACK, 7) && last_error == 24);
    CHECK(!PLATFORM(GetProcessInformation, ~0ul, 99, STACK, 8) && last_error == 50);
    CHECK(!PLATFORM(GetProcessAffinityMask, 0, STACK, STACK + 8) && last_error == 6);
    CHECK(!PLATFORM(IsWow64Process2, 123, STACK, 0) && last_error == 6);
    CHECK(!PLATFORM(IsWow64Process, ~0ul, 0) && last_error == 87);
    CHECK(!PLATFORM(GetMachineTypeAttributes, native, STACK) && load(STACK, 4) == 3);
    CHECK(PLATFORM(GetMachineTypeAttributes, 0xa641, STACK) == 0x80070032u);
    CHECK(PLATFORM(GetMachineTypeAttributes, 0xa64e, STACK) == 0x80070032u);
    CHECK(PLATFORM(GetMachineTypeAttributes, 0x14c, STACK) == 0x80070032u);
    PLATFORM(GetSystemInfo, STACK);
    CHECK(load(STACK, 2) == (arm ? 12u : 9u) && load(STACK + 24, 8) == 1 &&
          load(STACK + 32, 4) == 1);
    CHECK(!query_pages(load(STACK + 16, 8) + 1, STACK, 48) && last_error == 87);
    process_id = guest_pid(0);
    child_mode = 0;
}
// Simulate a previously running pair of threads and a diamond graph:
// A imports B and C, both import D. A second reference to B retains D,
// its GDI imports, and both TLS instances even when A and C disappear.
static void diamond(void) {
    static ExportTable test_tables[LibraryLimit];
    static u8 data[LibraryLimit][4 * Page], other[STRIDE];
    memset(data, 0, sizeof data);
    memset(test_tables, 0, sizeof test_tables);
    tables = test_tables;
    library_count = 4;
    for (unsigned i = 0; i < library_count; i++) {
        image_paths[i + 1] = (GuestImage){
            .path = {'C', ':', '\\', 'a' + i, '.', 'd', 'l', 'l'}, .name = 3, .length = 8};
        Module *m = libraries + i;
        tables[i].deferred_base = 0x400000ul + Capacity * i;
        *m = (Module){.bytes = data[i], .extent = 3 * Page, .modes = {R, R | W, R | W}};
        data[i][Page] = 7 + i;
        copy_writable(i, 0);
        CHECK(tables[i].pristine[1] == 3 && !tables[i].pristine[2]);
    }
    add_dependency(libraries, 1);
    add_dependency(libraries, 2);
    add_dependency(libraries + 1, 3);
    add_dependency(libraries + 2, 3);
    libraries[3].system_mask = 1u << Gdi32;
    extra_stack = other;
    thread_count = 2;
    thread_memory = 3;
    tls_modules = 2;
    tls_offset[1] = 16;
    tls_length = 24;
    tls_template[16] = 0xe3;
    inactive_tls = 2;
    library_events[3] = (LibraryEvents){.slot = 1, .length = 8};
    for (unsigned i = 0; i < 2; i++) {
        identity(i);
        save(TEB_AT(i) + 0x4000, 1, i + 2);
        CHECK(!load(TEB_AT(i) + 0x3008, 8));
    }
    memcpy(stack, "a.dll", 6);
    CHECK(!API(GetModuleHandleA, STACK) && !API(LoadLibraryExA, STACK, 0, 0x800));
    CHECK(!systems[Gdi32].va);
    u64 a = API(LoadLibraryA, STACK);
    CHECK(a == tables[0].deferred_base && systems[Gdi32].va && imports[ApiGetPixel]);
    check_list(9);
    memcpy(stack, "b.dll", 6);
    u64 b = API(LoadLibraryA, STACK), d = tables[3].deferred_base;
    CHECK(b == tables[1].deferred_base && module_at(d) == libraries + 3);
    for (unsigned i = 0; i < 2; i++) {
        u64 addr = TEB_AT(i) + 0x4010;
        CHECK(load(TEB_AT(i) + 0x3008, 8) == addr && load(addr, 8) == 0xe3);
        save(addr, 8, 88 + i);
    }
    save(d + Page, 8, 12);
    save(d + 2 * Page, 8, 13);
    handler_count = 1;
    CHECK(!cpu_access(d + 3 * Page, 1, R) && pending_trap == GuestAccess);
    pending_trap = handler_count = 0;
    CHECK(API(FreeLibrary, a) && !module_at(a) && module_at(b) && !libraries[2].va && module_at(d));
    CHECK(load(d + Page, 8) == 12 && load(d + 2 * Page, 8) == 13);
    check_list(7);
    reservation = d + Page;
    exclusive_bytes = 8;
    CHECK(API(FreeLibrary, b) && !module_at(d) && !systems[Gdi32].va && !imports[ApiGetPixel]);
    CHECK(!exclusive_bytes);
    check_list(4);
    for (unsigned i = 0; i < 2; i++) {
        CHECK(!load(TEB_AT(i) + 0x3008, 8) && !load(TEB_AT(i) + 0x4010, 8));
        CHECK(load(TEB_AT(i) + 0x4000, 8) == i + 2);
    }
    CHECK(API(LoadLibraryA, STACK) == b && load(d + Page, 8) == 10 && !load(d + 2 * Page, 8));
    CHECK(load(TEB_AT(0) + 0x4010, 8) == 0xe3 && load(TEB_AT(1) + 0x4010, 8) == 0xe3);
    CHECK(API(FreeLibrary, b) && !attached && !discovered);
    thread_count = thread_memory = 1;
    library_count = inactive_tls = tls_modules = tls_length = 0;
    tables = 0;
}
// The query buffer is mutable after GetFileVersionInfo returns. Recheck
// bounds and field units, including inner lengths, on every query.
static void version_layout(void) {
    u8 bytes[128] = {0};
    VersionNode root;
    const char signature[] = "VS_VERSION_INFO";
    for (unsigned i = 0; i < sizeof signature - 1; i++)
        bytes[6 + 2 * i] = signature[i];
    bytes[0] = 128;
    bytes[2] = 52;
    encode(bytes + 40, 4, 0xfeef04bd);
    bytes[92] = 36;
    bytes[98] = 'I';
    bytes[104] = 24;
    bytes[106] = 4;
    bytes[108] = 1;
    bytes[110] = 'K';
    encode(bytes + 116, 2, 0x65e5);
    encode(bytes + 118, 2, 0x672c);
    encode(bytes + 120, 2, 0x8a9e);
    // A four-byte unparsed trailer is not a version node.
    CHECK(!version_root(bytes, sizeof bytes, &root));
    bytes[104] = 20;
    bytes[92] = 32;
    bytes[0] = 124;
    for (unsigned n = 0; n < 124; n++)
        CHECK(!version_root(bytes, n, &root));
    CHECK(version_root(bytes, 124, &root));
    CHECK(root.value == 40 && root.count == 52 && root.children == 92);
    CHECK(!version_lookup(bytes, &root, (u16[]){'X'}, 1));
    CHECK(version_lookup(bytes, &root, (u16[]){'\\', 'i', '\\', 'k'}, 4));
    CHECK(root.text && root.value == 116 && root.count == 4);
    bytes[122] = 1;
    CHECK(!version_root(bytes, 124, &root));
    bytes[122] = 0;
    bytes[106] = 5;
    CHECK(!version_root(bytes, 124, &root));
    bytes[106] = 4;
    bytes[108] = 2;
    CHECK(!version_root(bytes, 124, &root));
    bytes[108] = 1;
    bytes[104] = 0;
    CHECK(!version_root(bytes, 124, &root));
    bytes[104] = 20;
    bytes[92] = 31;
    CHECK(!version_root(bytes, 124, &root));
}
void boot(void) {
    version_layout();
    system_bytes = storage;
    build_system_image = populate_system;
    for (arm = 0; arm <= 1; arm++) {
        system_profile();
        for (unsigned i = 1; i < SystemLimit; i++)
            if (i != NtKernel)
                check_table(i);
        memset(systems, 0, sizeof systems);
        memset(storage, 0, sizeof storage);
        memset(permanent, 0, sizeof permanent);
        memset(imports, 0, sizeof imports);
        lifetimes();
        diamond();
        memset(systems, 0, sizeof systems);
        memset(storage, 0, sizeof storage);
        memset(permanent, 0, sizeof permanent);
        memset(imports, 0, sizeof imports);
    }
    quit(0);
}
