typedef unsigned D;
typedef unsigned long long Q;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API int WriteFile(Q, const void *, D, D *, Q);
#define CHECK(cond, code)                                                                          \
    do {                                                                                           \
        if (!(cond))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
#include "../msipkg/report.h"
int _fltused;
static void field(D value) {
    if (pos)
        append(",");
    number(value);
}
// Return identical binary64 bit patterns, including the sign of zero.
// Every integral result in this table has an all-zero low half.
static void sample(Q bits) {
    Q out[4];
#ifdef __aarch64__
    __asm__ volatile("fmov d0, %x[v]\n"
                     "frintn d1, d0\nfrintm d2, d0\nfrintp d3, d0\nfrintz d4, d0\n"
                     "stp d1,d2,[%[to]]\nstp d3,d4,[%[to],#16]"
                     :
                     : [v] "r"(bits), [to] "r"(out)
                     : "v0", "v1", "v2", "v3", "v4", "memory");
#else
    unsigned short original;
    __asm__ volatile("fnstcw %0" : "=m"(original));
    for (D i = 0; i < 4; i++) {
        unsigned short current = (original & ~0xc00u) | (i << 10);
        __asm__ volatile("fldcw %[cw]\nfldl %[x]\nfrndint\nfstpl %[o]\nfnclex\nfldcw %[orig]"
                         : [o] "=m"(out[i])
                         : [cw] "m"(current), [x] "m"(bits), [orig] "m"(original)
                         : "memory");
    }
#endif
    for (D i = 0; i < 4; i++) {
        CHECK((D)out[i] == 0, 2);
        field(out[i] >> 32);
    }
}
void start(void) {
    static const Q values[] = {0,
                               0x3fd0000000000000ull,
                               0x3fe0000000000000ull,
                               0x3ff8000000000000ull,
                               0x4004000000000000ull,
                               0x400fffffffffffffull};
    for (D i = 0; i < sizeof values / sizeof values[0]; i++) {
        sample(values[i]);
        sample(values[i] | (1ull << 63));
    }
    finish(0);
}
