// Compile the call site with Clang's Windows control-flow guard checks.
// Both default handlers terminate if the loader did not install a checker.
#include "../msipkg/output.h"
typedef Q (*Operation)(Q, Q, Q, Q, Q, Q, Q, Q);
typedef void (*Checker)(void);
static void unavailable(void) {
    ExitProcess(39);
}
#pragma section(".rdata$guards", read)
__declspec(allocate(".rdata$guards")) Checker const __guard_check_icall_fptr = unavailable;
#ifndef __aarch64__
__declspec(allocate(".rdata$guards")) Checker const __guard_dispatch_icall_fptr = unavailable;
#endif
extern const B __guard_fids_table[], __guard_fids_count[], __guard_flags[];
extern const B __guard_iat_table[], __guard_iat_count[];
extern const B __guard_longjmp_table[], __guard_longjmp_count[];
static volatile Q cookie;
typedef struct {
    D size;
    B prefix[84];
    volatile Q *cookie;
    B reserved[16];
    Checker const *check, *dispatch;
    const B *table, *count, *flags;
    B integrity[8];
    const B *taken, *taken_count, *jumps, *jump_count;
    B tail[128];
} Config;
_Static_assert(sizeof(Config) == 320 && __builtin_offsetof(Config, check) == 112 &&
                   __builtin_offsetof(Config, flags) == 144 &&
                   __builtin_offsetof(Config, taken) == 160,
               "PE32+ guard offsets");
const Config _load_config_used = {.size = sizeof(Config),
                                  .cookie = &cookie,
                                  .check = &__guard_check_icall_fptr,
#ifndef __aarch64__
                                  .dispatch = &__guard_dispatch_icall_fptr,
#endif
                                  .table = __guard_fids_table,
                                  .count = __guard_fids_count,
                                  .flags = __guard_flags,
                                  .taken = __guard_iat_table,
                                  .taken_count = __guard_iat_count,
                                  .jumps = __guard_longjmp_table,
                                  .jump_count = __guard_longjmp_count};
__declspec(noinline) static Q combine(Q a, Q b, Q c, Q d, Q e, Q f, Q g, Q h) {
    return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h;
}
__declspec(noinline) static Q reverse(Q a, Q b, Q c, Q d, Q e, Q f, Q g, Q h) {
    return 8 * a + 7 * b + 6 * c + 5 * d + 4 * e + 3 * f + 2 * g + h;
}
static Operation volatile callbacks[] = {combine, reverse};
static volatile Q one = 1;
void start(void) {
    Q total = 0;
    for (D i = 0; i < 2; i++)
        total += callbacks[i](one, 2, 3, 4, 5, 6, 7, 8);
    CHECK(total == 324, 31);
    append("indirect=2 args=8 sum=");
    number((D)total);
    finish(0);
}
