// Original PE32+ load configuration, separately linked in each module.
typedef unsigned long long Q;
typedef unsigned long D;
#define PRESET 0x00002b992ddfa232ull
volatile Q __security_cookie = PRESET;
volatile D checked;
typedef struct {
    D size;
    unsigned char prefix[84];
    volatile Q *cookie;
    unsigned char tail[224];
} Config;
_Static_assert(sizeof(Config) == 320 && __builtin_offsetof(Config, cookie) == 88, "PE32+ config");
const Config _load_config_used = {.size = sizeof(Config), .cookie = &__security_cookie};
__declspec(dllimport) __declspec(noreturn) void ExitProcess(D);
__declspec(noinline) __attribute__((no_stack_protector)) void __security_check_cookie(Q candidate) {
    if (!candidate || candidate == PRESET || candidate != __security_cookie)
        ExitProcess(30);
    checked++;
}
