// Two threads select different rounding modes. Restore the caller's state
// before returning. Only the guest's register patterns are reported.
typedef unsigned D;
typedef unsigned long long Q;
typedef unsigned short W;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API int WriteFile(Q, const void *, D, D *, Q);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D WaitForSingleObject(Q, D);
API void Sleep(D);
API int CloseHandle(Q);
#define CHECK(cond, code)                                                                          \
    do {                                                                                           \
        if (!(cond))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
#include "../msipkg/report.h"
static volatile D report[2][6];
#ifdef __aarch64__
typedef struct {
    Q control, flags, lanes[4];
} __attribute__((aligned(16))) Image;
static void sample(Image *p) {
    Q c, f;
    __asm__ volatile("mrs %0,fpcr\nmrs %1,fpsr\nstp q16,q31,[%2,#16]"
                     : "=&r"(c), "=&r"(f)
                     : "r"(p)
                     : "memory");
    p->control = c;
    p->flags = f;
}
static void apply(const Image *p) {
    __asm__ volatile("msr fpcr,%0\nmsr fpsr,%1\nldp q16,q31,[%2,#16]" ::"r"(p->control),
                     "r"(p->flags), "r"(p)
                     : "v16", "v31", "memory");
}
#else
typedef union {
    unsigned char bytes[512];
    W words[256];
    D dwords[128];
    Q lanes[64];
} __attribute__((aligned(16))) Image;
#endif
static D work(void *param) {
    D i = (D)(Q)param, mode = i + 1;
    volatile D *out = report[i];
    Image saved, test, result;
    Q a = 0x1122334455667788ull + i, b = 0x9abcdef010213243ull + i;
#ifdef __aarch64__
    sample(&saved);
    test.control = mode << 22;
    test.flags = 1u << i;
    test.lanes[0] = a;
    test.lanes[1] = b;
    test.lanes[2] = ~a;
    test.lanes[3] = ~b;
    apply(&test);
    sample(&result);
    out[0] = result.control == test.control;
    out[1] = result.flags == test.flags;
    out[2] = result.lanes[0] == a && result.lanes[1] == b;
    out[3] = result.lanes[2] == ~a && result.lanes[3] == ~b;
#else
    __asm__ volatile("fxsave64 %0\nfxsave %1" : "=m"(saved), "=m"(test)::"memory");
    W control = 0x27f | (mode << 10);
    D mx = 0x1f80 | (mode << 13) | (1u << i);
    test.words[0] = control;
    test.dwords[6] = mx;
    test.lanes[20] = a;
    test.lanes[21] = b;
    test.lanes[50] = ~a;
    test.lanes[51] = ~b;
    result.lanes[58] = a;
    result.lanes[63] = b;
    __asm__ volatile("fxrstor %1\nfxsave64 %0"
                     : "+m"(result)
                     : "m"(test)
                     : "xmm0", "xmm15", "memory");
    out[0] = result.words[0] == control;
    out[1] = result.dwords[6] == mx;
    out[2] = result.lanes[20] == a && result.lanes[21] == b;
    out[3] = result.lanes[50] == ~a && result.lanes[51] == ~b;
    CHECK(result.lanes[58] == a && result.lanes[63] == b, 4);
#endif
    if (i) {
        Q h = CreateThread(0, 0, work, 0, 0, 0);
        CHECK(h && !WaitForSingleObject(h, 5000) && CloseHandle(h), 5);
    } else
        Sleep(0);
#ifdef __aarch64__
    sample(&result);
    out[4] = result.control == test.control;
    apply(&saved);
    sample(&result);
    out[5] = result.control == saved.control;
#else
    W read;
    D status;
    __asm__ volatile("fnstcw %0\nstmxcsr %1" : "=m"(read), "=m"(status)::"memory");
    out[4] = read == control && !((status ^ mx) & 0xffc0);
    __asm__ volatile("fninit\nfldcw %1\nfnstcw %0\nfxrstor64 %2"
                     : "=m"(read)
                     : "m"(control), "m"(saved)
                     : "xmm0", "xmm15", "memory");
    __asm__ volatile("fxsave %0" : "=m"(result)::"memory");
    out[5] =
        read == control && result.words[0] == saved.words[0] && result.dwords[6] == saved.dwords[6];
#endif
    return 0;
}
void start(void) {
    work((void *)1);
    for (D i = 0; i < 2; i++)
        for (D j = 0; j < 6; j++) {
            if (pos)
                append(",");
            number(report[i][j]);
        }
    finish(0);
}
