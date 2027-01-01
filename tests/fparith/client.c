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
// All source integers are exactly representable. Compare the four
// operations before a round-to-nearest-even conversion back to int32.
static void examine(int x, int y) {
    D add, sub, mul, div;
    unsigned char less, equal;
#ifdef __aarch64__
    __asm__ volatile("scvtf d0,%w[x]\nscvtf d1,%w[y]\n"
                     "fadd d2,d0,d1\nfcvtns %w[a],d2\n"
                     "fsub d2,d0,d1\nfcvtns %w[s],d2\n"
                     "fmul d2,d0,d1\nfcvtns %w[m],d2\n"
                     "fdiv d2,d0,d1\nfcvtns %w[d],d2\n"
                     "fcmp d0,d1\ncset %w[l],mi\ncset %w[e],eq"
                     : [a] "=r"(add), [s] "=r"(sub), [m] "=r"(mul), [d] "=r"(div), [l] "=r"(less),
                       [e] "=r"(equal)
                     : [x] "r"(x), [y] "r"(y)
                     : "v0", "v1", "v2", "cc");
#else
    __asm__ volatile(
        "fildl %[x]\nfiaddl %[y]\nfistpl %[a]\n"
        "fildl %[x]\nfisubl %[y]\nfistpl %[s]\n"
        "fildl %[x]\nfimull %[y]\nfistpl %[m]\n"
        "fildl %[x]\nfidivl %[y]\nfistpl %[d]\n"
        "fildl %[y]\nfildl %[x]\nfucomip %%st(1),%%st\nsetb %[l]\nsete %[e]\nfstp %%st(0)"
        : [a] "=&m"(add), [s] "=&m"(sub), [m] "=&m"(mul), [d] "=&m"(div), [l] "=q"(less),
          [e] "=q"(equal)
        : [x] "m"(x), [y] "m"(y)
        : "memory", "cc");
#endif
    field(add);
    field(sub);
    field(mul);
    field(div);
    field(less);
    field(equal);
}
void start(void) {
    static const int pairs[][2] = {{3, 2},  {-3, 2},  {5, -2},      {-5, -2},
                                   {0, -7}, {31, 31}, {-9000, 101}, {14431, -513}};
    for (D i = 0; i < sizeof pairs / sizeof pairs[0]; i++)
        examine(pairs[i][0], pairs[i][1]);
    finish(0);
}
