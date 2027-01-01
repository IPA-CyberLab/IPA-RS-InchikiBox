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
#include "../src/heap.h"
#include "../src/nls.h"
#include "../src/textarg.h"
#include "../src/thread.h"
#include "../src/modules.h"
#include "../src/versioninfo.h"
#include "../src/osversion.h"
#include "../src/virtual.h"
#include "../src/platform.h"
#include "../src/x64.h"
#include "../src/arm.h"
#define API(f, ...) module_api(Api##f, (u64[]){__VA_ARGS__, 0, 0, 0})
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            fail("systems check at line ", __LINE__);                                              \
    } while (0)
static u8 storage[SystemStorage];

static void check_table(unsigned index) {
    link_system(index, 1);
    Module *m = systems + index;
    u64 base = m->va;
    CHECK(!m->bytes && module_at(base) == m);
    CHECK(query_pages(base + SystemData, STACK, 48) == 48 && load(STACK + 36, 4) == 2);
    CHECK(query_pages(base + SystemText, STACK, 48) == 48 && load(STACK + 36, 4) == 32);
    CHECK(load(STACK + 8, 8) == base && load(STACK + 40, 4) == ImageState);
    CHECK(!m->bytes);
    // Reconstruct the expected slot order from the declared exports
    // independently of the loader's index, including shared entry points.
    unsigned by_slot[SystemSlots], used = 0;
    for (unsigned i = 0; i < ApiCount; i++)
        if (module_exports(index, i)) {
            CHECK(used < SystemSlots);
            u64 unbound = base + SystemText + used * GateStride;
            CHECK(!allowed_guard_target(unbound));
            pc = unbound;
            CHECK(!direct_service());
            by_slot[used++] = i;
            pc = bind_service(index, i);
            CHECK(pc == unbound && allowed_guard_target(pc));
            CHECK(!allowed_guard_target(pc + 1));
            CHECK(direct_service() && pc == GATE + i * GateStride);
            pc = bind_service(index, i) + 1;
            CHECK(!direct_service());
        }
    pc = base + SystemText + used * GateStride;
    CHECK(!direct_service() && !allowed_guard_target(pc));
    pc = base + SystemText - GateStride;
    CHECK(!direct_service() && !allowed_guard_target(pc));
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
        expected += module_exports(index, i);
    unsigned span = load(dir + 20, 4);
    CHECK(count && count == expected && (sparse_exports(index) ? span > count : span == count));
    if (index == Msi) {
        CHECK(load(dir + 16, 4) == 1);
        CHECK(count == 157 && span == 294);
        CHECK(numbered_service(Msi, 15) == ApiMsiConfigureProductA);
        CHECK(numbered_service(Msi, 16) == ApiMsiConfigureProductW);
        CHECK(numbered_service(Msi, 189) == ApiMsiConfigureProductExA);
        CHECK(numbered_service(Msi, 190) == ApiMsiConfigureProductExW);
        CHECK(numbered_service(Msi, 36) == ApiMsiEnumClientsA);
        CHECK(numbered_service(Msi, 37) == ApiMsiEnumClientsW);
        CHECK(numbered_service(Msi, 40) == ApiMsiEnumComponentsA);
        CHECK(numbered_service(Msi, 41) == ApiMsiEnumComponentsW);
        CHECK(numbered_service(Msi, 42) == ApiMsiEnumFeaturesA);
        CHECK(numbered_service(Msi, 43) == ApiMsiEnumFeaturesW);
        CHECK(numbered_service(Msi, 65) == ApiMsiGetProductCodeA);
        CHECK(numbered_service(Msi, 66) == ApiMsiGetProductCodeW);
        CHECK(numbered_service(Msi, 71) == ApiMsiGetProductPropertyA);
        CHECK(numbered_service(Msi, 72) == ApiMsiGetProductPropertyW);
        CHECK(numbered_service(Msi, 89) == ApiMsiLocateComponentA);
        CHECK(numbered_service(Msi, 90) == ApiMsiLocateComponentW);
        CHECK(numbered_service(Msi, 95) == ApiMsiOpenProductA);
        CHECK(numbered_service(Msi, 96) == ApiMsiOpenProductW);
        CHECK(numbered_service(Msi, 245) == ApiMsiEnumProductsExA);
        CHECK(numbered_service(Msi, 246) == ApiMsiEnumProductsExW);
        CHECK(numbered_service(Msi, 247) == ApiMsiGetProductInfoExA);
        CHECK(numbered_service(Msi, 263) == ApiMsiSourceListEnumSourcesA);
        CHECK(numbered_service(Msi, 264) == ApiMsiSourceListEnumSourcesW);
        CHECK(numbered_service(Msi, 265) == ApiMsiSourceListGetInfoA);
        CHECK(numbered_service(Msi, 266) == ApiMsiSourceListGetInfoW);
        CHECK(numbered_service(Msi, 271) == ApiMsiSourceListEnumMediaDisksA);
        CHECK(numbered_service(Msi, 272) == ApiMsiSourceListEnumMediaDisksW);
        CHECK(numbered_service(Msi, 248) == ApiMsiGetProductInfoExW);
        CHECK(numbered_service(Msi, 249) == ApiMsiQueryComponentStateA);
        CHECK(numbered_service(Msi, 250) == ApiMsiQueryComponentStateW);
        CHECK(numbered_service(Msi, 251) == ApiMsiQueryFeatureStateExA);
        CHECK(numbered_service(Msi, 252) == ApiMsiQueryFeatureStateExW);
        CHECK(numbered_service(Msi, 289) == ApiMsiEnumComponentsExA);
        CHECK(numbered_service(Msi, 290) == ApiMsiEnumComponentsExW);
        CHECK(numbered_service(Msi, 291) == ApiMsiEnumClientsExA);
        CHECK(numbered_service(Msi, 292) == ApiMsiEnumClientsExW);
        CHECK(numbered_service(Msi, 293) == ApiMsiGetComponentPathExA);
        CHECK(numbered_service(Msi, 294) == ApiMsiGetComponentPathExW);
        CHECK(numbered_service(Msi, 48) == ApiMsiGetLastErrorRecord);
        CHECK(numbered_service(Msi, 53) == ApiMsiGetFeatureCostA);
        CHECK(numbered_service(Msi, 54) == ApiMsiGetFeatureCostW);
        CHECK(numbered_service(Msi, 61) == ApiMsiGetFeatureValidStatesA);
        CHECK(numbered_service(Msi, 62) == ApiMsiGetFeatureValidStatesW);
        CHECK(numbered_service(Msi, 142) == ApiMsiVerifyDiskSpace);
        CHECK(numbered_service(Msi, 220) == ApiMsiEnumComponentCostsA);
        CHECK(numbered_service(Msi, 221) == ApiMsiEnumComponentCostsW);
        CHECK(numbered_service(Msi, 206) == ApiMsiSetFeatureAttributesA);
        CHECK(numbered_service(Msi, 207) == ApiMsiSetFeatureAttributesW);
        CHECK(numbered_service(Msi, 134) == ApiMsiSetComponentStateA);
        CHECK(numbered_service(Msi, 135) == ApiMsiSetComponentStateW);
        CHECK(numbered_service(Msi, 136) == ApiMsiSetExternalUIA);
        CHECK(numbered_service(Msi, 137) == ApiMsiSetExternalUIW);
        CHECK(numbered_service(Msi, 281) == ApiMsiSetExternalUIRecord);
        CHECK(API(GetProcAddress, base, 281) == bind_service(Msi, ApiMsiSetExternalUIRecord));
        CHECK(numbered_service(Msi, 138) == ApiMsiSetFeatureStateA);
        CHECK(numbered_service(Msi, 139) == ApiMsiSetFeatureStateW);
        CHECK(numbered_service(Msi, 140) == ApiMsiSetInstallLevel);
        CHECK(numbered_service(Msi, 146) == ApiMsiSetTargetPathA);
        CHECK(numbered_service(Msi, 147) == ApiMsiSetTargetPathW);
        CHECK(numbered_service(Msi, 161) == ApiMsiViewGetErrorA);
        CHECK(numbered_service(Msi, 162) == ApiMsiViewGetErrorW);
        CHECK(numbered_service(Msi, 167) == ApiMsiRecordClearData);
        CHECK(numbered_service(Msi, 156) == ApiMsiVerifyPackageA);
        CHECK(numbered_service(Msi, 157) == ApiMsiVerifyPackageW);
        CHECK(API(GetProcAddress, base, 214) == bind_service(Msi, ApiMsiIsProductElevatedA));
        CHECK(API(GetProcAddress, base, 215) == bind_service(Msi, ApiMsiIsProductElevatedW));
        CHECK(numbered_service(Msi, 218) == ApiMsiGetFileHashA);
        CHECK(numbered_service(Msi, 219) == ApiMsiGetFileHashW);
        CHECK(numbered_service(Msi, 194) == ApiMsiGetFileVersionA);
        CHECK(numbered_service(Msi, 195) == ApiMsiGetFileVersionW);
        CHECK(numbered_service(Msi, 63) == ApiMsiGetLanguage);
        CHECK(service_number(ApiMsiGetLanguage) == 63);
        CHECK(numbered_service(Msi, 110) == ApiMsiQueryFeatureStateA);
        CHECK(numbered_service(Msi, 111) == ApiMsiQueryFeatureStateW);
        CHECK(numbered_service(Msi, 172) == ApiMsiGetComponentPathA);
        CHECK(numbered_service(Msi, 173) == ApiMsiGetComponentPathW);
        CHECK(numbered_service(Msi, 58) == ApiMsiGetFeatureStateW);
        CHECK(numbered_service(Msi, 50) == ApiMsiGetComponentStateA);
        CHECK(numbered_service(Msi, 55) == ApiMsiGetFeatureInfoA);
        CHECK(numbered_service(Msi, 56) == ApiMsiGetFeatureInfoW);
        CHECK(numbered_service(Msi, 57) == ApiMsiGetFeatureStateA);
        CHECK(numbered_service(Msi, 75) == ApiMsiGetSourcePathA);
        CHECK(numbered_service(Msi, 79) == ApiMsiGetTargetPathA);
        CHECK(API(GetProcAddress, base, 56) == bind_service(Msi, ApiMsiGetFeatureInfoW));
        CHECK(API(GetProcAddress, base, 54) == bind_service(Msi, ApiMsiGetFeatureCostW));
        CHECK(API(GetProcAddress, base, 59) == bind_service(Msi, ApiMsiGetFeatureUsageA));
        CHECK(API(GetProcAddress, base, 60) == bind_service(Msi, ApiMsiGetFeatureUsageW));
        CHECK(API(GetProcAddress, base, 104) == bind_service(Msi, ApiMsiProvideComponentA));
        CHECK(API(GetProcAddress, base, 107) == bind_service(Msi, ApiMsiProvideComponentW));
        CHECK(API(GetProcAddress, base, 154) == bind_service(Msi, ApiMsiUseFeatureA));
        CHECK(API(GetProcAddress, base, 155) == bind_service(Msi, ApiMsiUseFeatureW));
        CHECK(API(GetProcAddress, base, 192) == bind_service(Msi, ApiMsiUseFeatureExA));
        CHECK(API(GetProcAddress, base, 193) == bind_service(Msi, ApiMsiUseFeatureExW));
        CHECK(!API(GetProcAddress, base, 105) && last_error == 127);
        CHECK(numbered_service(Msi, 143) == ApiMsiSetMode);
        CHECK(numbered_service(Msi, 8) == ApiMsiCloseHandle);
        CHECK(numbered_service(Msi, 17) == ApiMsiCreateRecord);
        CHECK(numbered_service(Msi, 121) == ApiMsiRecordSetInteger);
        CHECK(numbered_service(Msi, 171) == ApiMsiFormatRecordW);
        CHECK(numbered_service(Kernel32, 17) == ApiCount);
        CHECK(parse_export_number("#17") == 17);
        CHECK(!parse_export_number("#65536") && !parse_export_number("#") &&
              !parse_export_number("#17A"));
    }
    if (index == OleAut) {
        CHECK(numbered_service(OleAut, 2) == ApiSysAllocString);
        CHECK(numbered_service(OleAut, 6) == ApiSysFreeString);
        CHECK(numbered_service(OleAut, 8) == ApiVariantInit);
        CHECK(numbered_service(OleAut, 9) == ApiVariantClear);
    }
    if (index == ActiveDs) {
        CHECK(numbered_service(ActiveDs, 3) == ApiADsGetObject);
        CHECK(!API(GetProcAddress, base, 2) && last_error == 127);
    }
    if (index == Shlwapi) {
        CHECK(numbered_service(Shlwapi, 12) == ApiSHCreateMemStream);
        CHECK(numbered_service(Shlwapi, 588) == ApiAssocQueryStringA);
        CHECK(numbered_service(Shlwapi, 591) == ApiAssocQueryStringW);
        CHECK(numbered_service(Shlwapi, 176) == ApiIUnknown_QueryService);
        CHECK(!API(GetProcAddress, base, 175) && last_error == 127);
    }
    if (sparse_exports(index)) {
        for (unsigned n = 1; n <= span; n++) {
            unsigned id = numbered_service(index, n);
            u32 address = load(targets + 4 * (n - 1), 4);
            if (id == ApiCount) {
                CHECK(!address);
                CHECK(!API(GetProcAddress, base, n) && last_error == 127);
            } else {
                CHECK(service_number(id) == n && services[id].module == index);
                CHECK(address >= SystemText && address < SystemText + used * GateStride);
                CHECK((address - SystemText) % GateStride == 0);
                CHECK(by_slot[(address - SystemText) / GateStride] == id);
                CHECK(API(GetProcAddress, base, n) == base + address);
            }
        }
    }
    unsigned previous = 0;
    for (unsigned i = 0; i < count; i++) {
        u64 name = base + load(names + 4 * i, 4);
        u32 ordinal = load(ordinals + 2 * i, 2);
        CHECK(ordinal < span);
        u64 proc = base + load(targets + 4 * ordinal, 4);
        CHECK(API(GetProcAddress, base, name) == proc);
        CHECK(API(GetProcAddress, base, ordinal + 1) == proc);
        CHECK(proc >= base + SystemText && proc < base + SystemData);
        unsigned slot = (proc - base - SystemText) / GateStride;
        CHECK(slot < used && proc == base + SystemText + slot * GateStride);
        unsigned id = by_slot[slot];
        for (unsigned j = 0;; j++) {
            u8 ch = services[id].name[j];
            CHECK(load(name + j, 1) == ch);
            if (!ch)
                break;
        }
        CHECK(allowed_guard_target(proc) && !allowed_guard_target(proc + 8));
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
    CHECK(!API(GetProcAddress, base, span + 1) && last_error == 182);
    CHECK(!API(GetProcAddress, base, 0) && last_error == 87);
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
// The fixture for lifetimes starts with only the classic modules loaded.
// Exercise a *non-pinned* second exporter of the same service here.
static void contract_lifetime(void) {
    const char *bad[] = {
        "api-ms-win-core-file-l1-1-1.dll", "api-ms-win-core-file-l1-1-0.dll.dll",
        "api-ms-win-core-file-l1-1-0.",    "api-ms-win-core-file-l1-1-0.d",
        "api-ms-win-core-file-l1-1-0.dl",  "api-ms-win-core-file-l1-1-0.dll/other.dll",
        "ext-ms-win-core-file-l1-1-0.dll"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) {
        unsigned n = 0;
        do {
            stack[n] = bad[i][n];
        } while (bad[i][n++]);
        CHECK(!API(LoadLibraryExA, STACK, 0, 0x800) && last_error == 126);
    }
    check_list(3);
    static const char file[] = "API-ms-win-core-file-l1-1-0";
    static const u16 env[] = u"api-ms-win-core-processenvironment-l1-1-0.DLL";
    static const char process[] = "api-ms-win-core-processthreads-l1-1-0.dll";
    static const char routine[] = "WriteFile";
    u64 name = STACK + 512, symbol = STACK + 1024;
    memcpy(stack + 512, file, sizeof file);
    CHECK(!API(GetModuleHandleA, name) && last_error == 126);
    u64 h = API(LoadLibraryExA, name, 0, 0x800);
    CHECK(h && h == systems[KernelBase].va && references[KernelBase] == 1);
    CHECK(API(GetModuleHandleA, name) == h && references[KernelBase] == 1);
    memcpy(stack + 512, env, sizeof env);
    CHECK(API(LoadLibraryW, name) == h && references[KernelBase] == 2);
    check_list(4);
    memcpy(stack + 512, process, sizeof process);
    CHECK(API(GetModuleHandleA, name) == systems[Kernel32].va);
    memcpy(stack + 1024, routine, sizeof routine);
    u64 first = API(GetProcAddress, h, symbol);
    u64 other = API(GetProcAddress, systems[Kernel32].va, symbol);
    CHECK(first && other && first != other);
    CHECK(imports[ApiWriteFile] == ((1u << KernelBase) | (1u << Kernel32)));
    CHECK(API(FreeLibrary, h) && references[KernelBase] == 1);
    pc = first;
    CHECK(direct_service() && pc == GATE + GateStride * ApiWriteFile);
    CHECK(API(FreeLibrary, h) && !references[KernelBase] && !module_at(first));
    CHECK(imports[ApiWriteFile] == 1u << Kernel32);
    pc = first;
    CHECK(!direct_service() && !allowed_guard_target(first) && allowed_guard_target(other));
    pc = other;
    CHECK(direct_service() && pc == GATE + GateStride * ApiWriteFile);
    CHECK(!API(FreeLibrary, h) && last_error == 6);
    check_list(3);
    static const char rt[] = "api-ms-win-core-winrt-l1-1-0.dll";
    static const char strings[] = "API-MS-WIN-CORE-WINRT-STRING-L1-1-0";
    memcpy(stack + 512, rt, sizeof rt);
    h = API(LoadLibraryA, name);
    CHECK(h && h == systems[ComBase].va);
    memcpy(stack + 1024, "RoInitialize", sizeof "RoInitialize");
    CHECK(API(GetProcAddress, h, symbol));
    memcpy(stack + 512, strings, sizeof strings);
    CHECK(API(LoadLibraryA, name) == h && references[ComBase] == 2);
    memcpy(stack + 1024, "WindowsCreateString", sizeof "WindowsCreateString");
    CHECK(API(GetProcAddress, h, symbol));
    CHECK(imports[ApiWindowsCreateString] == (1ul << ComBase));
    CHECK(API(FreeLibrary, h) && API(FreeLibrary, h));
    CHECK(!imports[ApiWindowsCreateString] && !imports[ApiRoInitialize]);
    check_list(3);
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
    contract_lifetime();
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
static void stack_reservation_requests(void) {
    unsigned sp = arm ? 31 : 4;
    u64 old_sp = reg[sp], top = stack_top(0), out = top - 32;
    u64 old_limit = load(MAIN_TEB + 16, 8);
    reg[sp] = top - 64;
    CHECK(!PLATFORM(SetThreadStackGuarantee, 0) && last_error == 87);
    save(out, 8, 0xeefedda900000001ul);
    CHECK(PLATFORM(SetThreadStackGuarantee, out));
    CHECK(load(out, 8) == 0xeefedda900000000ul && guarantees[0].bytes == 2 * Page);
    u64 edge = STACK + 3 * Page;
    CHECK(load(MAIN_TEB + 16, 8) == edge);
    reg[sp] = edge + 128;
    save(out, 4, 3 * Page);
    CHECK(!PLATFORM(SetThreadStackGuarantee, out) && last_error == 87);
    CHECK(load(out, 4) == 2 * Page && guarantees[0].bytes == 2 * Page);
    reg[sp] = top - 64;
    save(out, 4, 0xffffffffu);
    CHECK(!PLATFORM(SetThreadStackGuarantee, out) && last_error == 87);
    CHECK(load(out, 8) == 0xeefedda900002000ul && load(MAIN_TEB + 16, 8) == edge);
    save(out, 4, 3 * Page);
    reg[sp] = top + 16;
    CHECK(!PLATFORM(SetThreadStackGuarantee, out) && last_error == 50);
    reg[sp] = top - 64;
    CHECK(consume_stack_guard(0, edge - 8));
    CHECK(!PLATFORM(SetThreadStackGuarantee, out) && last_error == 50);
    save(out, 4, 0);
    CHECK(PLATFORM(SetThreadStackGuarantee, out) && load(out, 4) == 2 * Page);
    CHECK(guarantees[0].tripped && load(MAIN_TEB + 16, 8) == STACK);
    guarantees[0] = (StackGuarantee){0};
    save(MAIN_TEB + 16, 8, old_limit);
    reg[sp] = old_sp;
}
static void system_profile(void) {
    process_id = guest_pid(1);
    child_mode = 1;
    u64 parent = guest_pid(0);
    u32 native = arm ? 0xaa64 : 0x8664;
    last_error = 321;
    CHECK(PLATFORM(IsProcessorFeaturePresent, 12) == 1);
    CHECK(PLATFORM(IsProcessorFeaturePresent, 10) == (u64)!arm);
    CHECK(PLATFORM(IsProcessorFeaturePresent, 29) == (u64)arm);
    CHECK(!PLATFORM(IsProcessorFeaturePresent, 39));
    CHECK(!PLATFORM(IsProcessorFeaturePresent, 0xffffffff));
    CHECK(PLATFORM(IsProcessorFeaturePresent, 0xaabbccdd0000000cul) == 1 && last_error == 321);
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
        library_paths[0][i] = (GuestImage){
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
#define ROOT_START "<assembly xmlns='urn:schemas-microsoft-com:asm.v1' manifestVersion='1.0'>"
#define ROOT_END "</assembly>"
#define COMPAT_NS "urn:schemas-microsoft-com:compatibility.v1"
#define APPS "<compatibility xmlns='" COMPAT_NS "'><application>"
#define END_APPS "</application></compatibility>"
#define CURRENT "{8E0f7A12-bfb3-4fe8-B9A5-48fd50a15a9a}"
#define WIN81 "{1f676c76-80e1-4239-95bb-83d0f6d0da78}"
#define AS_INVOKER(level, ui)                                                                      \
    "<trustInfo xmlns='urn:schemas-microsoft-com:asm.v3'><security>"                               \
    "<requestedPrivileges><requestedExecutionLevel level='" level "' uiAccess='" ui "'/>"          \
    "</requestedPrivileges></security></trustInfo>"
#define XML(s) xml_profile((const u8 *)(s), sizeof(s) - 1)
#define COMPAT_CURRENT "<supportedOS Id='" CURRENT "'/>"
#define SETTINGS_OPEN "<u:application xmlns:u='urn:schemas-microsoft-com:asm.v3'>"
#define SETTINGS_CLOSE "</u:application>"
#define DPI_OLD(value)                                                                             \
    "<u:windowsSettings xmlns='http://schemas.microsoft.com/SMI/2005/WindowsSettings'>"            \
    "<dpiAware>" value "</dpiAware></u:windowsSettings>"
#define DPI_NEW(value)                                                                             \
    "<u:windowsSettings xmlns='http://schemas.microsoft.com/SMI/2016/WindowsSettings'>"            \
    "<dpiAwareness>" value "</dpiAwareness></u:windowsSettings>"
#define COMMON_ID(name, key)                                                                       \
    "<dependency><dependentAssembly><assemblyIdentity name='" name "' type='win32' "               \
    "version='6.0.0.0' processorArchitecture='*' language='*' publicKeyToken='" key "'/>"          \
    "</dependentAssembly></dependency>"
static void manifest_choices(void) {
    CHECK(XML(ROOT_START APPS COMPAT_CURRENT
              "<maxversiontested Id='10.0.26100.1'/><maxversiontested Id='10.0.19041.0'/>"
              END_APPS SETTINGS_OPEN DPI_OLD("true/pm") DPI_NEW(" PerMonitorV2 , PerMonitor ")
                  SETTINGS_CLOSE COMMON_ID("Microsoft.Windows.Common-Controls", "6595B64144CCF1DF")
                      ROOT_END) == Windows11Apps);
    CHECK(app_policy.tested == 2 && app_policy.highest[2] == 26100 && app_policy.highest[3] == 1);
    CHECK(app_policy.common_controls == 6 && process_dpi() == DpiMonitorV2);
    CHECK(dpi_valid(-4ul) && dpi_class(-4ul) == 2 && dpi_class(-3ul) == 2);
    CHECK(!dpi_valid(0) && !dpi_valid(-6ul) && dpi_class(0) == ~0u);
    CHECK(XML(ROOT_START APPS "<maxversiontested Id='10.0.1.0'/>" END_APPS ROOT_END) < 0);
    CHECK(XML(ROOT_START APPS COMPAT_CURRENT "<maxversiontested Id='10.0.65536.0'/>"
                  END_APPS ROOT_END) < 0);
    CHECK(XML(ROOT_START APPS COMPAT_CURRENT "<maxversiontested Id='10.0.1.'/>"
                  END_APPS ROOT_END) < 0);
    CHECK(XML(ROOT_START APPS COMPAT_CURRENT "<maxversiontested Id='1.2.3.4x'/>"
                  END_APPS ROOT_END) < 0);
    CHECK(XML(ROOT_START "<dependency/>" ROOT_END) < 0);
    CHECK(XML(ROOT_START "<dependency><dependentAssembly/></dependency>" ROOT_END) < 0);
    CHECK(XML(ROOT_START COMMON_ID("Microsoft.Windows.Common-Controls", "6595B64144CCF1DE")
                  ROOT_END) < 0);
    CHECK(XML(ROOT_START COMMON_ID("Other", "6595B64144CCF1DF") ROOT_END) < 0);
    CHECK(XML(ROOT_START SETTINGS_OPEN DPI_NEW("system") DPI_NEW("system") SETTINGS_CLOSE
                  ROOT_END) < 0);
    CHECK(XML(ROOT_START SETTINGS_OPEN DPI_OLD("TRUE") DPI_OLD("false") SETTINGS_CLOSE
                  ROOT_END) < 0);
    CHECK(XML(ROOT_START SETTINGS_OPEN DPI_NEW("system, ") SETTINGS_CLOSE ROOT_END) < 0);
    CHECK(XML(ROOT_START SETTINGS_OPEN DPI_NEW("other") SETTINGS_CLOSE ROOT_END) < 0);
    CHECK(XML(ROOT_START SETTINGS_OPEN DPI_OLD("true/pm") "<u:windowsSettings/>"
                  SETTINGS_CLOSE ROOT_END) < 0);
    CHECK(XML(ROOT_START SETTINGS_OPEN "<u:windowsSettings><dpiAware>true</dpiAware>"
              "</u:windowsSettings>" SETTINGS_CLOSE ROOT_END) < 0);
    CHECK(process_dpi() == DpiMonitorV2 && app_policy.common_controls == 6);
    CHECK(XML(ROOT_START SETTINGS_OPEN DPI_OLD("true/pm") SETTINGS_CLOSE ROOT_END) == LegacyApps);
    CHECK(process_dpi() == DpiMonitor && !app_policy.common_controls);
    CHECK(XML(ROOT_START SETTINGS_OPEN DPI_NEW("unaware") DPI_OLD("TRUE") SETTINGS_CLOSE
                  ROOT_END) == LegacyApps);
    CHECK(process_dpi() == DpiUnaware);
    CHECK(XML(ROOT_START SETTINGS_OPEN DPI_NEW("System") SETTINGS_CLOSE ROOT_END) == LegacyApps);
    CHECK(process_dpi() == DpiSystem);
    CHECK(XML(ROOT_START ROOT_END) == LegacyApps && process_dpi() == DpiUnaware);
}
static void manifests(void) {
    manifest_choices();
    CHECK(XML(ROOT_START ROOT_END) == LegacyApps);
    CHECK(XML(ROOT_START "<!--" APPS "<supportedOS Id='" CURRENT "'/>" END_APPS "-->"
                         "<description>日本語" CURRENT "</description>"
                         "<assemblyIdentity name='" CURRENT
                         "' version='1.0.0.0'/>" ROOT_END) == LegacyApps);
    CHECK(XML("\xef\xbb\xbf<?xml version='1.0' standalone='yes'?>\n" ROOT_START APPS
              "<supportedOS Id='" WIN81 "'/>" END_APPS AS_INVOKER("asInvoker", "false")
                  ROOT_END) == Windows81Apps);
    CHECK(XML(ROOT_START "<c:compatibility xmlns:c='" COMPAT_NS "'><c:application>"
                         "<c:supportedOS Id='" CURRENT "'/><c:supportedOS Id='" WIN81 "'/>"
                         "</c:application></c:compatibility>" ROOT_END) == Windows11Apps);
    CHECK(XML(ROOT_START APPS "<supportedOS Id='" CURRENT
                              "' xmlns='unexpected'/>" END_APPS ROOT_END) < 0);
    CHECK(XML(ROOT_START "<supportedOS Id='" CURRENT "'/>" ROOT_END) < 0);
    CHECK(XML(ROOT_START APPS "<supportedOS Id='" CURRENT "' Id='" WIN81 "'/>" END_APPS ROOT_END) <
          0);
    CHECK(XML(ROOT_START APPS "<supportedOS Id='not a GUID'/>" END_APPS ROOT_END) < 0);
    CHECK(XML(ROOT_START APPS END_APPS APPS END_APPS ROOT_END) < 0);
    CHECK(XML(ROOT_START AS_INVOKER("requireAdministrator", "false") ROOT_END) < 0);
    CHECK(XML(ROOT_START AS_INVOKER("asInvoker", "true") ROOT_END) < 0);
    CHECK(XML(ROOT_START ROOT_END ROOT_START ROOT_END) < 0);
    CHECK(XML(ROOT_START "<description></assembly>") < 0);
    CHECK(XML(ROOT_START "<description>\xc0\x80</description>" ROOT_END) < 0);
    CHECK(XML(ROOT_START "<description>&user;</description>" ROOT_END) < 0);
    CHECK(XML(ROOT_START "<!--a--b-->" ROOT_END) < 0);
    CHECK(XML(ROOT_START ROOT_END "\0") < 0);
    CHECK(XML("<?xml version='1.0' encoding='utf-16'?>" ROOT_START ROOT_END) < 0);
    CHECK(XML("<!DOCTYPE assembly SYSTEM 'elsewhere'>" ROOT_START ROOT_END) < 0);
    CHECK(XML("<a:assembly manifestVersion='1.0'/>") < 0);
    CHECK(xml_profile(0, 65537) < 0);
    static const u8 manifest[] =
        ROOT_START APPS "<supportedOS Id='" CURRENT "'/>" END_APPS ROOT_END;
    for (unsigned i = 0; i < sizeof manifest - 1; i++)
        CHECK(xml_profile(manifest, i) < 0);
}
#define OS_API(f, ...) os_version_api(Api##f, (u64[]){__VA_ARGS__, 0, 0, 0})
static void os_api_checks(void) {
    CHECK(!OS_API(GetVersionExW, 0) && last_error == 87);
    CHECK(OS_API(RtlGetVersion, 0) == NtFault);
    CHECK(OS_API(RtlVerifyVersionInfo, 0, 1, 0) == NtFault && last_error == 87);
    app_level = LegacyApps;
    CHECK(OS_API(GetVersion, 0) == (6u | (2u << 8) | (9200u << 16)));
    app_level = Windows81Apps;
    CHECK(OS_API(GetVersion, 0) == (6u | (3u << 8) | (9600u << 16)));
    app_level = Windows11Apps;
    CHECK(OS_API(GetVersion, 0) == (10u | (26300u << 16)));
    save(STACK, 4, 284);
    save(STACK + 282, 2, 0x1234);
    CHECK(!OS_API(RtlGetVersion, STACK) && load(STACK + 282, 2) == 0x1201);
    CHECK(OS_API(GetVersionExW, STACK) && load(STACK + 282, 2) == 1);
    u64 all = 0;
    for (unsigned field = 1; field <= 128; field *= 2)
        all = OS_API(VerSetConditionMask, all, field, field == 64 ? 6 : 1);
    CHECK(OS_API(VerifyVersionInfoW, STACK, 255, all));
    save(STACK + 12, 4, 26301);
    CHECK(!OS_API(VerifyVersionInfoW, STACK, 255, all) && last_error == 1150);
    CHECK(!OS_API(RtlVerifyVersionInfo, STACK, 251, all) && last_error == 1150);
    save(STACK + 276, 2, 1);
    CHECK(OS_API(RtlVerifyVersionInfo, STACK, 51, all) == NtVersionMismatch);
    save(STACK + 4, 4, 9);
    u64 ge = 0;
    for (unsigned field = 1; field <= 32; field *= 2)
        ge = OS_API(VerSetConditionMask, ge, field, 3);
    CHECK(!OS_API(RtlVerifyVersionInfo, STACK, 51, ge));
    CHECK(OS_API(RtlVerifyVersionInfo, STACK, 55, ge) == NtVersionMismatch);
    app_level = LegacyApps;
}
static void section_moves(void) {
    CHECK(input_room(Capacity) == Capacity + 1);
    CHECK(input_room(Capacity + 1) == 2 * Capacity);
    CHECK(input_room(ImageLimit) == ImageLimit + 1);
    CHECK(reference_room(Capacity + 1) == Capacity + 65536);
    CHECK(reference_room(LargeExeLimit) == LargeExeLimit);
    for (unsigned n = 1; n <= LargeExeLimit; n += 4093) {
        u64 keep = reference_room(n);
        CHECK(keep >= n && keep <= input_room(n));
        CHECK(keep == input_room(n) || !(keep & 65535));
    }
    // Compare the overlapping implementation with a separate input and
    // output oracle. Vary both sets of gaps, including a zero-fill section.
    for (unsigned pattern = 0; pattern < 65536; pattern++) {
        u8 actual[80], expected[80] = {0};
        PeSlice slices[4];
        for (unsigned j = 0; j < sizeof(actual); j++)
            actual[j] = j + 1;
        memcpy(expected, actual, 8);
        unsigned src = 8, dst = 8;
        for (unsigned i = 0; i < 4; i++) {
            unsigned gap = pattern >> (4 * i);
            src += gap & 3;
            dst += (gap >> 2) & 3;
            unsigned n = i == 1 && (pattern & 1) ? 0 : 7;
            slices[i] = (PeSlice){dst, src, n};
            memcpy(expected + dst, actual + src, n);
            src += n;
            dst += 7;
        }
        unsigned occupied = 52 + (pattern & 15);
        memcpy(expected + occupied, actual + occupied, sizeof(actual) - occupied);
        place_sections(actual, slices, 4, 8, occupied);
        for (unsigned j = 0; j < sizeof(actual); j++)
            CHECK(actual[j] == expected[j]);
    }
}
// Exercise reload and the physical/virtual distinction without consulting
// a guest application. Only the two dense ends are initially present.
static void sparse_reload(void) {
    static u8 store[7 * ZeroBlock];
    static ExportTable table;
    ZeroSection z = {
        .first = ZeroBlock, .end = 64 * ZeroBlock, .used = 2 * ZeroBlock, .limit = sizeof store};
    ExportTable *previous = tables;
    tables = &table;
    Module *m = libraries;
    Module old = *m;
    *m = (Module){.bytes = store, .zero = &z, .room = sizeof store, .extent = z.end + ZeroBlock};
    set_image_mode(m, ZeroBlock / Page, R | W);
    set_image_mode(m, ZeroBlock / Page + 1, R);
    CHECK(dense_length(m) == z.used && module_room(m) >= m->extent);
    CHECK(image_mode(m, z.first / Page) == (R | W) && image_mode(m, z.end / Page + 1) == R);
    CHECK(!image_mode(m, m->extent / Page) && !image_mode(m, ~0ul));
    // Sparse pages are indexed by guest address. No backing or write is
    // required for protection changes. A later unchangeable page must
    // reject a span without partially applying it or returning old state.
    unsigned previous_count = library_count;
    library_count = 1;
    m->va = 0x180000000ul;
    u64 last = m->va + z.end - 1;
    save(STACK, 4, 99);
    CHECK(!protect_pages(last, Page + 2, 2, STACK) && last_error == 5 && load(STACK, 4) == 99);
    CHECK(mapped_mode(m, z.end / Page - 1) == (R | W));
    CHECK(protect_pages(last, 2, 2, STACK) && load(STACK, 4) == 4);
    CHECK(mapped_mode(m, z.end / Page - 1) == R && mapped_mode(m, z.end / Page) == R);
    CHECK(image_mode(m, z.end / Page) == (R | W));
    CHECK(query_pages(last - 2 * Page, STACK + 32, 48) == 48 && load(STACK + 56, 8) == 2 * Page);
    CHECK(protect_pages(last, 2, 4, STACK) && load(STACK, 4) == 2);
    CHECK(mapped_mode(m, z.end / Page) == (R | W) && z.used == 2 * ZeroBlock);
    m->va = 0;
    library_count = previous_count;
    CHECK(image_table(m, z.end, Page) == store + ZeroBlock);
    CHECK(!zero_span(m, z.first + 8, 1, 1) && z.used == 2 * ZeroBlock);
    CHECK(!zero_span(m, z.end - 1, 2, 1) && !zero_span(m, z.first - 1, 2, 1));
    store[ZeroBlock] = 0x6a;
    unsigned split = z.first + ZeroBlock - 2;
    u8 *both = zero_span(m, split, 4, 0);
    CHECK(!decode(both, 4) && z.used == 4 * ZeroBlock);
    encode(both, 4, 0x04030201);
    copy_writable(0, 0);
    CHECK(z.baseline == 4 * ZeroBlock && z.limit == sizeof store - 3 * Page);
    for (unsigned i = 0; i < 3; i++) {
        u8 *end = zero_span(m, z.end - 5, 1, 0);
        CHECK(!*end && z.used == 5 * ZeroBlock);
        *end = 81;
        store[ZeroBlock] = 0;
        encode(both, 4, 0);
        copy_writable(0, 1);
        CHECK(!zero_span(m, z.end - 5, 1, 1) && z.used == z.baseline);
        CHECK(store[ZeroBlock] == 0x6a && decode(both, 4) == 0x04030201);
    }
    // An optional read across two non-adjacent host blocks must not
    // return a pointer into a different virtual block or allocate memory.
    zero_span(m, z.end - 1, 1, 0);
    zero_span(m, z.end - ZeroBlock - 1, 1, 0);
    CHECK(!zero_span(m, z.end - ZeroBlock - 1, 2, 1) && z.used == 6 * ZeroBlock);
    set_image_mode(m, ZeroBlock / Page, 0);
    set_image_mode(m, ZeroBlock / Page + 1, 0);
    *m = old;
    tables = previous;
}
// Compact two dense images under a fixed budget. The original guest
// reservations, the DLL reload copy and the stack must remain disjoint.
static void installer_slots(void) {
    static u8 space[4 * Capacity + 4 * 1024 * 1024];
    static ExportTable table;
    ExportTable *previous = tables;
    tables = &table;
    Module *m = libraries;
    Module old = *m;
    Module app = {.room = Capacity, .extent = 4 * Page};
    *m = (Module){.room = Capacity, .extent = 7 * Page, .va = 0x140000000ul};
    m->modes[1] = R;
    m->modes[3] = m->modes[6] = R | W;
    installer_arena = (ImageArena){space, sizeof space, 0};
    CHECK(open_slot(&app) && app.bytes == space);
    close_slot(&app, 0);
    CHECK(image_storage(&app) == app.extent && module_room(&app) == Capacity);
    CHECK(open_slot(m) && m->bytes == space + app.extent);
    close_slot(m, 1);
    CHECK(image_storage(m) == 9 * Page && module_room(m) == Capacity);
    m->bytes[3 * Page] = 7;
    m->bytes[7 * Page - 1] = 21;
    unsigned count = library_count;
    library_count = 1;
    CHECK(resolve_address(m->va + 7 * Page - 1, 1, R, OptionalRead) == m->bytes + 7 * Page - 1);
    CHECK(!resolve_address(m->va + 7 * Page - 1, 2, R, OptionalRead));
    CHECK(!resolve_address(m->va + 9 * Page, 1, R, OptionalRead));
    CHECK(!open_slot(m));
    ZeroSection z = {0};
    Module sparse = {.zero = &z, .room = Capacity, .extent = 3 * Capacity};
    CHECK(open_slot(&sparse) && sparse.bytes == m->bytes + 9 * Page);
    close_slot(&sparse, 1);
    CHECK(!sparse.retained && image_storage(&sparse) == Capacity);
    finish_slots();
    CHECK(!installer_arena.base && stack_pool == sparse.bytes + Capacity);
    CHECK(stack_pool_size == StackPoolLimit);
    sparse.bytes[0] = 31;
    copy_writable(0, 0);
    m->bytes[3 * Page] = m->bytes[7 * Page - 1] = 0;
    stack_pool[0] = 35;
    copy_writable(0, 1);
    CHECK(m->bytes[3 * Page] == 7 && m->bytes[7 * Page - 1] == 21);
    CHECK(sparse.bytes[0] == 31 && stack_pool[0] == 35);
    default_stack_reserve = 1 << 20;
    StackRegion r;
    CHECK(plan_stack(StackPoolLimit, 0, &r) && r.commit == StackPoolLimit);
    CHECK(!plan_stack(StackPoolLimit + 1, 0, &r));
    default_stack_reserve = 0;
    stack_pool = 0;
    stack_pool_size = 0;
    library_count = count;
    *m = old;
    tables = previous;
}
static void unequal_image_slots(void) {
    const u64 start = 0x180000000ul;
    exe.va = start + Capacity;
    exe.room = Capacity;
    library_count = 1;
    current = libraries;
    current->room = ImageLimit;
    CHECK(!module_at(start) && !module_at(start + ImageLimit - 1));
    CHECK(module_overlap(start, ImageLimit));
    CHECK(!module_overlap(start - Capacity, 2 * Capacity));
    CHECK(module_base(start, 1, 0) == start + ImageLimit);
    current->va = start + ImageLimit;
    CHECK(module_at(current->va + ImageLimit - 1) == current);
    CHECK(!module_at(current->va + ImageLimit));
    CHECK(module_overlap(current->va - Capacity, 2 * Capacity));
    CHECK(!module_overlap(current->va + ImageLimit, Capacity));
    current->va = exe.va = 0;
    current->room = exe.room = library_count = 0;
    current = &exe;
}
static void last_loader_entry(void) {
    unsigned last = LoadedLimit - 1, slot = LibraryLimit - 1;
    GuestImage *path = &library_paths[process_slot()][slot];
    GuestImage original = *path;
    path->length = ImageUnits - 1;
    for (unsigned i = 0; i < path->length; i++)
        path->path[i] = 'A' + i % 26;
    path->path[path->length] = 0;
    loader_bytes = list_memory;
    loaded_count = 0;
    for (unsigned i = 0; i < LoadedLimit; i++)
        add_loaded(i);
    u64 entry = LOADER_DATA + EntryBase + last * EntryStride;
    CHECK(load(LOADER_DATA + MemoryList + 8, 8) == entry + MemoryLinks);
    CHECK(load(entry + MemoryLinks, 8) == LOADER_DATA + MemoryList);
    CHECK(load(entry + 72, 2) == 2 * path->length);
    u64 string = load(entry + 80, 8);
    CHECK(string == entry + EntryName && string + 2 * ImageUnits <= LOADER_DATA + LoaderSpan);
    CHECK(load(string + 2 * (ImageUnits - 2), 2) == path->path[ImageUnits - 2]);
    CHECK(!load(string + 2 * (ImageUnits - 1), 2));
    loaded_count = 0;
    *path = original;
}
static void com_access(void) {
    handler_count = 1;
    CHECK(!com_pages);
    CHECK(!cpu_access(COM_TABLE, 8, R) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(!cpu_access(COM_CODE, 4, X) && pending_trap == GuestAccess);
    pending_trap = 0;
    com_pages = 1;
    CHECK(cpu_access(COM_TABLE, 8, R) == com_data);
    CHECK(cpu_access(COM_CODE, 4, X) == com_code);
    CHECK(!cpu_access(COM_TABLE, 8, W) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(!cpu_access(COM_TABLE, 4, X) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(!cpu_access(COM_CODE, 4, W) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(!cpu_access(COM_CODE + Page - 2, 4, X) && pending_trap == GuestAccess);
    pending_trap = 0;
    u64 table = COM_TABLE + ComStride, code = COM_CODE + ComStride;
    CHECK(!cpu_access(table, 8, R) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(query_pages(table, STACK, 48) == 48 && load(STACK + 32, 4) == FreeState);
    com_pages = 2;
    CHECK(cpu_access(table, 8, R) == com_data + Page);
    CHECK(cpu_access(code, 4, X) == com_code + Page);
    CHECK(query_pages(table, STACK, 48) == 48 && load(STACK + 24, 8) == Page &&
          load(STACK + 36, 4) == 2);
    CHECK(query_pages(code, STACK, 48) == 48 && load(STACK + 24, 8) == Page &&
          load(STACK + 36, 4) == 0x20);
    CHECK(!cpu_access(table, 1, W) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(!cpu_access(table, 1, X) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(!cpu_access(code, 1, W) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(!cpu_access(code - 1, 2, R) && pending_trap == GuestAccess);
    pending_trap = 0;
    CHECK(!cpu_access(code + Page, 1, X) && pending_trap == GuestAccess);
    pending_trap = handler_count = com_pages = 0;
}
static void check_io_turn(void) {
    unsigned count = thread_count, prior = running;
    GuestThread saved[3];
    memcpy(saved, threads, sizeof saved);
    memset(threads, 0, sizeof saved);
    thread_count = 3;
    running = 0;
    CHECK(next_runnable() == 1);
    threads[2].state = Blocked;
    threads[2].waiting_on = WATCH_WAIT;
    resume_wait(threads + 2, 1);
    CHECK(threads[2].io_ready && next_runnable() == 2 && !threads[2].io_ready);
    completed_io(threads + 2);
    CHECK(next_runnable() == 1 && next_runnable() == 2);
    CHECK(next_runnable() == 1);
    disable_process_boost = 1;
    completed_io(threads + 2);
    CHECK(!threads[2].io_ready && next_runnable() == 1);
    disable_process_boost = 0;
    threads[2].disable_boost = 1;
    completed_io(threads + 2);
    CHECK(!threads[2].io_ready && next_runnable() == 1);
    threads[2].disable_boost = 0;
    threads[2].state = Blocked;
    threads[2].waiting_on = WATCH_WAIT;
    resume_wait(threads + 2, WaitTimedOut);
    CHECK(!threads[2].io_ready);
    threads[2].state = Runnable;
    threads[1].priority = -2;
    threads[2].priority = 2;
    CHECK(next_runnable() == 2);
    threads[2].suspensions = 1;
    CHECK(next_runnable() == running);
    threads[2].suspensions = 0;
    threads[0].priority = 15;
    CHECK(next_runnable() == running);
    threads[0].report_yield = ReportSwitch;
    CHECK(next_runnable() == 2);
    threads[1].priority = 2;
    CHECK(next_runnable() == 1);
    threads[0].report_yield = 0;
    threads[0].priority = -15;
    threads[1].state = Blocked;
    threads[2].state = Suspended;
    CHECK(next_runnable() == running);
    for (unsigned i = 0; i < 3; i++)
        threads[i].state = Blocked;
    CHECK(next_runnable() == ThreadLimit);
    memcpy(threads, saved, sizeof saved);
    thread_count = count;
    running = prior;
}
// Exercise the production acquisition loop with synthetic batches. There
// is no reader override or test mode in the worker build.
static unsigned entropy_calls, entropy_case;
static long fake_entropy(unsigned op, void *dest, unsigned n, unsigned flags) {
    CHECK(op == (Audit == 0xc000003e ? 318 : 278) && !flags && dest == &process_random);
    CHECK(n == (dynamic_set ? sizeof process_random : 8 * (1 + InitialCookies)));
    ++entropy_calls;
    if (entropy_case == 1)
        return -13;
    if (entropy_case == 2)
        return n - 1;
    if (entropy_case == 3)
        return n; // Remain all zero.
    if (entropy_calls == 1)
        return -4;
    process_random.pointer = 0xbbcc001122334455ull;
    for (unsigned i = 0; i < n / 8 - 1; ++i)
        process_random.cookie[i] = i + 1;
    if (entropy_calls == 2)
        process_random.cookie[n / 8 - 2] = cookie_default;
    if (entropy_calls == 3)
        process_random.cookie[n / 8 - 2] = 0;
    return n;
}
#pragma push_macro("call")
#undef call
#define call fake_entropy
#include "../src/workerseed.h"
#pragma pop_macro("call")
static void entropy_batches(void) {
    for (int use = 0; use < 2; ++use) {
        dynamic_set = use;
        for (entropy_case = 1; entropy_case <= 4; ++entropy_case) {
            entropy_calls = 0;
            memset(&process_random, 0, sizeof process_random);
            long result = prepare_process_random();
            CHECK(result == (entropy_case == 1 ? -13 : entropy_case < 4 ? -5 : 0));
            CHECK(entropy_calls == (entropy_case <= 2 ? 1 : 4));
            CHECK(pointer_mask == (entropy_case == 4 ? 0xbbcc001122334455ull : 0));
            CHECK(!process_random.pointer);
            pointer_mask = 0;
        }
    }
    dynamic_set = 0;
    memset(&process_random, 0, sizeof process_random);
}
// Inject short reads, interruptions and failures only into this unit.
// Check erasure directly without ever printing or sampling live bytes.
static unsigned source_step;
static long test_source(unsigned op, u8 *dest, unsigned n, unsigned flags) {
    CHECK(op == (Audit == 0xc000003e ? 318 : 278) && !flags);
    switch (++source_step) {
    case 1:
        CHECK(n == 16384);
        return -4;
    case 2:
        CHECK(n == 16384);
        dest[0] = 5;
        dest[1] = 6;
        return 2;
    case 3:
        CHECK(n == 16382);
        memset(dest, 9, n);
        return n;
    case 4:
        return -13;
    case 5:
        return 0;
    default:
        return n + 1;
    }
}
#pragma push_macro("call")
#undef call
#define call test_source
#include "../src/guestentropy.h"
#pragma pop_macro("call")
static void random_bytes(void) {
    CHECK(!give_entropy(STACK, 1));
    CHECK(!prepare_entropy() && source_step == 3 && entropy_left == EntropyLimit);
    CHECK(give_entropy(0, 0) && give_entropy(STACK, 3));
    CHECK(load(STACK, 2) == 0x0605 && load(STACK + 2, 1) == 9);
    CHECK(!guest_entropy[0] && !guest_entropy[1] && !guest_entropy[2] && guest_entropy[3] == 9);
    CHECK(!give_entropy(0, ~0ul) && !give_entropy(0, EntropyLimit - 2));
    CHECK(guest_entropy[3] == 9 && entropy_left == EntropyLimit - 3);
    CHECK(give_entropy(STACK, EntropyLimit - 3) && !entropy_left && !give_entropy(STACK, 1));
    for (unsigned i = 0; i < EntropyLimit; ++i)
        CHECK(!guest_entropy[i]);
    for (unsigned i = 0; i < 3; ++i) {
        memset(guest_entropy, 3, EntropyLimit);
        CHECK(prepare_entropy() == (i ? -5 : -13) && !entropy_left);
        for (unsigned j = 0; j < EntropyLimit; ++j)
            CHECK(!guest_entropy[j]);
    }
    memset(stack, 0, sizeof stack);
}
static void image_cookies(void) {
    // Deliberately synthetic words. No live process values are read here.
    static u8 image[Page * 2];
    Module m = {.va = 0x140000000ull, .bytes = image, .extent = sizeof image};
    m.modes[1] = R | W;
    u8 *p = image + Page + 8;
    u64 at = m.va + Page + 8;
    for (unsigned i = 0; i <= LibraryLimit; ++i)
        process_random.cookie[i] = i + 1;
    CHECK(valid_cookie_batch(InitialCookies));
    process_random.cookie[1] = 0xabcd000000000000ull;
    CHECK(!valid_cookie_batch(InitialCookies));
    process_random.cookie[1] = 0x12342b992ddfa232ull;
    CHECK(!valid_cookie_batch(InitialCookies));
    process_random.cookie[1] = 0xabcd000000000001ull;
    CHECK(!valid_cookie_batch(InitialCookies));
    for (unsigned i = 0; i <= LibraryLimit; ++i) {
        u64 seed = 0xcd127711ee31a001ull + i;
        m.loader_cookie = m.activated = 0;
        process_random.cookie[i] = seed;
        encode(p, 8, 0);
        seed_image_cookie(&m, i, at);
        activate_cookie(&m);
        CHECK(!decode(p, 8) && process_random.cookie[i] == seed && !m.activated);
        encode(p, 8, 0xdefabc5634267503ull);
        seed_image_cookie(&m, i, at);
        CHECK(decode(p, 8) == 0xdefabc5634267503ull && process_random.cookie[i] == seed);
        encode(p, 8, 0x00002b992ddfa232ull);
        seed_image_cookie(&m, i, at);
        CHECK(!process_random.cookie[i]);
        activate_cookie(&m);
        CHECK(m.activated && !used_reloads);
        CHECK(decode(p, 8) == 0x00007711ee31a001ull + i);
    }
    for (unsigned i = 0; i < ReloadCookies; ++i) {
        process_random.cookie[InitialCookies + i] = 0x1122000044556677ull + i;
        activate_cookie(&m);
        CHECK(used_reloads == i + 1 && !process_random.cookie[InitialCookies + i]);
        CHECK(decode(p, 8) == 0x44556677ull + i);
    }
    used_reloads = 0;
}
static void guard_registers(void) {
    static u8 image[Page * 3];
    Module original = exe;
    u64 base = 0x140000000ull, target = base + 0x1214, caller = base + 0x1100;
    exe = (Module){.va = base,
                   .bytes = image,
                   .extent = sizeof image,
                   .guard_table = 0x2000,
                   .guard_count = 3,
                   .guard_dispatch = !arm};
    exe.modes[1] = R | X;
    exe.modes[2] = R;
    encode(image + 0x2000, 4, 0x1000);
    encode(image + 0x2004, 4, 0x1110);
    encode(image + 0x2008, 4, 0x1214);
    CHECK(allowed_guard_target(base + 0x1000) && allowed_guard_target(base + 0x1110) &&
          allowed_guard_target(target));
    CHECK(!allowed_guard_target(target + 1) && !allowed_guard_target(caller) &&
          !allowed_guard_target(base + 0x2000) && !allowed_guard_target(GUARD_CHECK) &&
          !allowed_guard_target(GATE));
    for (unsigned dispatch = 0; dispatch <= !arm; dispatch++) {
        for (unsigned i = 0; i < 32; i++)
            reg[i] = 37 + 5 * i;
        if (arm) {
            reg[30] = caller;
            reg[31] = STACK + 256;
            reg[15] = target;
        } else {
            reg[4] = STACK + 264;
            save(reg[4], 8, caller);
            reg[dispatch ? 0 : 1] = target;
        }
        u64 saved[32];
        memcpy(saved, reg, sizeof saved);
        pc = dispatch ? GUARD_DISPATCH : GUARD_CHECK;
        guard_call();
        CHECK(pc == (dispatch ? target : caller));
        for (unsigned i = 0; i < 32; i++)
            CHECK(reg[i] == saved[i] + (!arm && !dispatch && i == 4 ? 8 : 0));
    }
    memset(reg, 0, sizeof reg);
    pc = 0;
    exe = original;
}
static void export_index_storage(void) {
    u8 owners[ApiCount] = {0};
    unsigned total = 0;
    // Build in a different order than the PE tests below. A second
    // pass and a PE reload must both reuse the same stable offsets.
    for (unsigned module = SystemLimit; --module;) {
        if (module == NtKernel)
            continue;
        const SystemExports *table = index_exports(module);
        unsigned pos = 0;
        for (unsigned i = 0; i < ApiCount; ++i)
            if (module_exports(module, i)) {
                CHECK(++owners[i] <= ExportOwners);
                CHECK(pos < table->count && table->ids[pos++] == i);
            }
        CHECK(pos == table->count && pos <= SystemSlots);
        total += pos;
    }
    CHECK(total == system_id_count && total <= ExportCapacity);
    for (unsigned module = 1; module < SystemLimit; module++)
        if (module != NtKernel)
            CHECK(index_exports(module) == system_exports + module && system_id_count == total);
    CHECK(owners[ApiNormalizeString] == 3 && owners[ApiIsNormalizedString] == 3);
    _Static_assert(sizeof system_exports + sizeof system_ids + sizeof system_id_count <
                       SystemLimit * (sizeof(unsigned) + sizeof(u16) * SystemSlots),
                   "compact system index");
}
static void image_protections(void) {
    _Static_assert(sizeof systems[0].modes == SystemSpan / Page, "system page count");
    for (unsigned i = 0; i < SystemLimit; ++i)
        CHECK(!extra_mode(systems + i, InlineModes));
    for (unsigned slot = 0; slot <= LibraryLimit; ++slot) {
        Module *m = slot ? libraries + slot - 1 : &exe;
        unsigned pages = (slot ? ImageLimit : LargeExeLimit) / Page;
        for (unsigned page = 0; page < pages; ++page)
            set_image_mode(m, page, 1 + (page + slot) % 7);
        CHECK(!dense_mode(m, pages) && !dense_mode(m, ~0ul));
    }
    for (unsigned slot = 0; slot <= LibraryLimit; ++slot) {
        Module *m = slot ? libraries + slot - 1 : &exe;
        unsigned pages = (slot ? ImageLimit : LargeExeLimit) / Page;
        for (unsigned page = 0; page < pages; ++page) {
            CHECK(image_mode(m, page) == 1 + (page + slot) % 7);
            set_image_mode(m, page, 0);
        }
    }
}
void boot(void) {
    image_protections();
    entropy_batches();
    random_bytes();
    check_io_turn();
    section_moves();
    unequal_image_slots();
    sparse_reload();
    installer_slots();
    manifests();
    version_layout();
    system_bytes = storage;
    build_system_image = populate_system;
    export_index_storage();
    unsigned cached_ids = system_id_count;
    for (arm = 0; arm <= 1; arm++) {
        image_cookies();
        guard_registers();
        com_access();
        stack_reservation_requests();
        system_profile();
        os_api_checks();
        for (unsigned i = 1; i < SystemLimit; i++)
            if (i != NtKernel)
                check_table(i);
        CHECK(system_id_count == cached_ids);
        memset(systems, 0, sizeof systems);
        memset(storage, 0, sizeof storage);
        memset(permanent, 0, sizeof permanent);
        memset(imports, 0, sizeof imports);
        lifetimes();
        diamond();
        last_loader_entry();
        memset(systems, 0, sizeof systems);
        memset(storage, 0, sizeof storage);
        memset(permanent, 0, sizeof permanent);
        memset(imports, 0, sizeof imports);
    }
    quit(0);
}
