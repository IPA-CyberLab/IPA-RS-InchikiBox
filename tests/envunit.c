#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *what, u64 n) {
    say(what);
    hex(n);
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/heap.h"
#include "../src/nls.h"
#define PROCESS_PARAMETERS (PEB + 0x800ul)
#include "../src/variables.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
#define ENV(id, ...) environment_api(Api##id, (u64[]){__VA_ARGS__})
#define NAME STACK
#define VALUE (STACK + 4096)
#define OUTPUT (STACK + 8192)
#define INVOKE_KEY(name, value)                                                                    \
    do {                                                                                           \
        memcpy(access_at(NAME, sizeof(name), W), name, sizeof(name));                              \
        memcpy(access_at(VALUE, sizeof(value), W), value, sizeof(value));                          \
        CHECK(ENV(SetEnvironmentVariableW, NAME, VALUE));                                          \
    } while (0)
#include "tempdir/unit.h"
#include "shellpath/unit.h"
#include "cchforms/unit.h"
#include "argvfirst/unit.h"
static void check_installed_path(void) {
    CHECK(env_machine_node(&env_machine_root) && env_machine_node(&env_machine_key));
    CHECK(!env_machine_node(&(Name){u"SYSTEM\\Anything"}));
    CHECK(!machine_software(&env_machine_key));
    CHECK(!valid_path_folder(&(Name){u"bin;Windows"}));
    CHECK(!valid_path_folder(&(Name){u"bin%PATH%"}));
    CHECK(!valid_path_folder(&(Name){u"..\\Folder"}));
    CHECK(!valid_path_folder(&(Name){u"C:\\Windows"}));
    Name folder = {u"GuestApp\\bin"}, decoded = {0};
    CHECK(valid_path_folder(&folder));
    RegistryValue value = {.type = 2, .name = env_path_name};
    value.size = encode_machine_path(value.data, &folder);
    CHECK(decode_machine_path(&value, &decoded) && same_name(&decoded, &folder));
    value.data[0] ^= 1;
    CHECK(!decode_machine_path(&value, &decoded));
    value.data[0] ^= 1;
    value.size--;
    CHECK(!decode_machine_path(&value, &decoded));
    value.size++;
    value.type = 1;
    CHECK(!decode_machine_path(&value, &decoded));
    value.type = 2;
    value.data[value.size - 2] = 1;
    CHECK(!decode_machine_path(&value, &decoded));
    session_path_folder = folder;
    static const u16 supplied[] = u"Path=Explicit\0";
    static const u16 name[] = u"Path";
    static const u16 result[] = u"C:\\Inchiki;C:\\Inchiki\\GuestApp\\bin\\";
    memcpy(access_at(NAME, sizeof name, W), name, sizeof name);
    for (arm = 0; arm < 2; ++arm) {
        install_environment(0, 0);
        CHECK(ENV(GetEnvironmentVariableW, NAME, OUTPUT, 64) == sizeof result / 2 - 1);
        for (unsigned j = 0; j < sizeof result / 2; ++j)
            CHECK(load(OUTPUT + j * 2, 2) == result[j]);
        unsigned n = var_size;
        u8 copy[EnvBytes];
        memcpy(copy, var_page, n);
        install_environment(copy, n);
        CHECK(var_size == n && ENV(GetEnvironmentVariableW, NAME, OUTPUT, 64) == sizeof result / 2 - 1);
        install_environment((const u8 *)supplied, sizeof supplied);
        CHECK(ENV(GetEnvironmentVariableW, NAME, OUTPUT, 64) == 8);
        CHECK(load(OUTPUT, 2) == 'E');
    }
    session_path_folder = (Name){0};
    arm = 0;
}
void boot(void) {
    static u8 data[HeapBytes];
    pool = data;
    const u16 empty[] = {0, 0};
    install_environment((const u8 *)empty, sizeof empty);
    CHECK(load(PROCESS_PARAMETERS + 128, 8) == VARIABLES);
    CHECK(valid_environment(var_page, var_size) && var_size == 4);
    INVOKE_KEY(u"z", u"last");
    INVOKE_KEY(u"A", u"first");
    INVOKE_KEY(u"B", u"=2");
    const u16 ordered[] = u"A=first\0B==2\0z=last\0";
    CHECK(var_size == sizeof ordered);
    for (unsigned i = 0; i < var_size; i += 2)
        CHECK(decode(var_page + i, 2) == ordered[i / 2]);
    u64 snapshot = ENV(GetEnvironmentStringsW, 0);
    CHECK(snapshot && !heap_api(ApiHeapFree, (u64[]){PROCESS_HEAP, 0, snapshot}));
    CHECK(heap_api(ApiGlobalFree, (u64[]){snapshot}) == snapshot);
    CHECK(!ENV(FreeEnvironmentStringsW, snapshot + 2));
    CHECK(ENV(FreeEnvironmentStringsW, snapshot) && !ENV(FreeEnvironmentStringsW, snapshot));
    CHECK(!block_count);
    for (unsigned i = 0; i < EnvBytes; i += 2)
        save(VALUE + i, 2, 'X');
    save(VALUE + EnvBytes, 2, 0);
    CHECK(!ENV(SetEnvironmentVariableW, NAME, VALUE));
    CHECK(var_size == sizeof ordered);
    for (unsigned i = 0; i < var_size; i += 2)
        CHECK(decode(var_page + i, 2) == ordered[i / 2]);
    CHECK(ENV(GetEnvironmentVariableW, NAME, OUTPUT, 3) == 2 && load(OUTPUT, 4) == 0x32003d);
    for (unsigned i = 0; i < 3; i++) {
        save(NAME, 2, "baz"[i]);
        CHECK(ENV(SetEnvironmentVariableW, NAME, 0));
        CHECK(valid_environment(var_page, var_size));
    }
    CHECK(var_size == 4);
    INVOKE_KEY(u"AB", u"あい");
    const char name[] = "ab";
    memcpy(access_at(NAME, sizeof name, W), name, sizeof name);
    CHECK(ENV(GetEnvironmentVariableA, NAME, 0, 0) == 5);
    CHECK(ENV(GetEnvironmentVariableA, NAME, OUTPUT, 5) == 4 && load(OUTPUT, 4) == 0xa282a082);
    save(VARIABLES + var_size - 2, 2, 1);
    CHECK(!ENV(GetEnvironmentStringsW, 0) && last_error == 13);
    Message m = {.op = Launch};
    CHECK(!launch_environment(&m, 0, 0) && !m.n);
    for (arm = 0; arm < 2; arm++) {
        install_environment(0, 0);
        const u16 key[] = u"PROCESSOR_ARCHITECTURE";
        memcpy(access_at(NAME, sizeof key, W), key, sizeof key);
        CHECK(ENV(GetEnvironmentVariableW, NAME, OUTPUT, 8) == 5);
        CHECK(load(OUTPUT + 2, 2) == (arm ? 'R' : 'M'));
    }
    test_shell();
    test_pathcch();
    test_argv();
    test_temporary();
    check_installed_path();
    quit(0);
}
