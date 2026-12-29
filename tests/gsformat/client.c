// Original /GS ABI test. The compiler inserts checks into guarded().
// Observe only whether the loader replaced the test sentinel.
#include "../msipkg/output.h"
#ifdef OTHER_SENTINEL
#define INITIAL 0x1122334455667788ull
#else
#define INITIAL 0x00002b992ddfa232ull
#endif
volatile Q __security_cookie = INITIAL;
typedef struct {
    D size;
    B prefix[84];
    volatile Q *cookie;
    B tail[224];
} Config;
_Static_assert(sizeof(Config) == 320 && __builtin_offsetof(Config, cookie) == 88,
               "PE32+ load configuration");
const Config _load_config_used = {.size = sizeof(Config), .cookie = &__security_cookie};
static volatile D checked;
__declspec(noinline) __attribute__((no_stack_protector)) void __security_check_cookie(Q candidate) {
    if (!candidate || candidate != __security_cookie)
        ExitProcess(34);
    checked++;
}
__declspec(noinline) static D guarded(D which) {
    volatile B buffer[48];
    buffer[which] = which + 17;
    return buffer[which];
}
void start(void) {
    Q token = __security_cookie;
    D before = checked;
    CHECK(guarded(0) == 17 && guarded(47) == 64, 31);
    D calls = checked - before;
    CHECK(token && token == __security_cookie && calls == 2, 32);
    // Report only whether the public 64-bit guard has its high word clear.
    // No seed, cookie, memory or stack address may appear in a comparison.
    append("initialized=");
    number(token != INITIAL);
    append(" high-clear=");
    number((token >> 48) == 0);
    append(" checks=");
    number(calls);
    finish(0);
}
