// Use each ISA's own rounding instructions. Halfway cases must distinguish
// ties-to-even from truncation in both directions.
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
static volatile double source[] = {0.5,  -0.5,    1.5,      -1.5,     2.5,
                                   -2.5, 127.125, -127.875, 32768.25, -32768.25};
static void probe(double x) {
    D n, d, u, t;
#ifdef __aarch64__
    __asm__ volatile("fcvtns %w0,%d4\nfcvtms %w1,%d4\nfcvtps %w2,%d4\nfcvtzs %w3,%d4"
                     : "=r"(n), "=r"(d), "=r"(u), "=r"(t)
                     : "w"(x));
#else
    unsigned short old, nearest = 0x27f, down = 0x67f, up = 0xa7f, trunc = 0xe7f;
    unsigned char raw[10];
    __asm__ volatile(
        "fnstcw %[old]\nfldl %[v]\nfstpt %[raw]\nfldt %[raw]\n"
        "fldcw %[near]\nfistl %[n]\n"
        "fldcw %[down]\nfistl %[d]\n"
        "fldcw %[up]\nfistl %[u]\n"
        "fldcw %[trunc]\nfistpl %[t]\nfldcw %[old]"
        : [old] "=&m"(old), [raw] "=&m"(raw), [n] "=m"(n), [d] "=m"(d), [u] "=m"(u), [t] "=m"(t)
        : [v] "m"(x), [near] "m"(nearest), [down] "m"(down), [up] "m"(up), [trunc] "m"(trunc)
        : "memory");
#endif
    field(n);
    field(d);
    field(u);
    field(t);
}
void start(void) {
    for (D i = 0; i < sizeof source / sizeof source[0]; i++)
        probe(source[i]);
    Q v = 0x8011223344556000ull, result;
#ifdef __aarch64__
    __asm__ volatile("scvtf d17,%1\nfcvtzs %0,d17" : "=r"(result) : "r"(v) : "v17");
#else
    __asm__ volatile("fildq %1\nfld1\nfxch %%st(1)\nfchs\nfabs\nfchs\nfistpq %0\nfstp %%st(0)"
                     : "=m"(result)
                     : "m"(v)
                     : "memory");
#endif
    field((D)result);
    field(result >> 32);
    finish(0);
}
