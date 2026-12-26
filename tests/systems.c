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
void boot(void) {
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
        memset(systems, 0, sizeof systems);
        memset(storage, 0, sizeof storage);
        memset(permanent, 0, sizeof permanent);
        memset(imports, 0, sizeof imports);
    }
    quit(0);
}
