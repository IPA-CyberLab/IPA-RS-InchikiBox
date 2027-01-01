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
// Compare binary64 with nearest-even rounding at 53 significant bits.
// Preserve the x87 control word for our caller.
static void sample(Q v) {
    Q result;
#ifdef __aarch64__
    __asm__ volatile("fmov d0,%x[in]\nfsqrt d1,d0\nfmov %x[out],d1"
                     : [out] "=r"(result)
                     : [in] "r"(v)
                     : "v0", "v1");
#else
    unsigned short saved, cw = 0x27f;
    __asm__ volatile("fnstcw %[old]\nfldcw %[cw]\nfldl %[in]\nfsqrt\nfstpl %[out]\n"
                     "fnclex\nfldcw %[old]"
                     : [old] "=&m"(saved), [out] "=m"(result)
                     : [cw] "m"(cw), [in] "m"(v)
                     : "memory");
#endif
    field(result >> 32);
    field((D)result);
}
void start(void) {
    static const Q values[] = {0ull,
                               0x8000000000000000ull,
                               1ull,
                               2ull,
                               3ull,
                               0x000fffffffffffffull,
                               0x0010000000000000ull,
                               0x0010000000000001ull,
                               0x3fb999999999999aull,
                               0x3fe0000000000000ull,
                               0x3fefffffffffffffull,
                               0x3ff0000000000000ull,
                               0x3ff0000000000001ull,
                               0x3fffffffffffffffull,
                               0x4000000000000000ull,
                               0x4000000000000001ull,
                               0x4002000000000000ull,
                               0x4008000000000000ull,
                               0x400fffffffffffffull,
                               0x4010000000000000ull,
                               0x4010000000000001ull,
                               0x4022000000000000ull,
                               0x7fefffffffffffffull,
                               0x7ff0000000000000ull};
    for (D i = 0; i < sizeof values / sizeof *values; i++)
        sample(values[i]);
    finish(0);
}
