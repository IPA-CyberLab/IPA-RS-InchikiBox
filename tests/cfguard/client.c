// Compile the call site with Clang's Windows control-flow guard checks.
// Both default handlers terminate if the loader did not install a checker.
#include "../msipkg/output.h"
typedef Q (*Operation)(Q, Q, Q, Q, Q, Q, Q, Q);
#include "policy.h"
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
#ifdef WITH_DISPATCH_SLOT
    Checker dispatch = *(Checker const volatile *)&__guard_dispatch_icall_fptr;
    CHECK(dispatch, 32);
#ifdef __aarch64__
    // Negative path only in the private runtime. Invoke the dispatch
    // slot itself. It must never be treated as an ARM64 call checker.
    if (private_profile()) {
        __asm__ volatile("blr %0" : : "r"(dispatch) : "x30", "memory");
        ExitProcess(33);
    }
#endif
    append("dispatch-slot=1 ");
#endif
    append("indirect=2 args=8 sum=");
    number((D)total);
    finish(0);
}
