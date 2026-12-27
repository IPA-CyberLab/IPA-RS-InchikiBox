// Pure guest observation. Windows hardware can offer more optional features
// than the virtual processor. Report the mask, never a host identifier.
typedef unsigned U;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
API int IsProcessorFeaturePresent(U);
API int QueryPerformanceCounter(Q *);
API int QueryPerformanceFrequency(Q *);
API void Sleep(U);
API void SetLastError(U);
API U GetLastError(void);
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
#define CHECK(p, step)                                                                             \
    do {                                                                                           \
        if (!(p))                                                                                  \
            ExitProcess(step);                                                                     \
    } while (0)
#ifdef _M_X64
typedef struct {
    U a, b, c, d;
} Leaf;
static Leaf cpuid(U leaf) {
    U b, c = 0, d;
    __asm__ volatile("cpuid" : "+a"(leaf), "=b"(b), "+c"(c), "=d"(d));
    return (Leaf){leaf, b, c, d};
}
static Q ticks(void) {
    U low, high;
    __asm__ volatile("lfence\nrdtsc\nlfence" : "=a"(low), "=d"(high) : : "memory");
    return ((Q)high << 32) | low;
}
static Q ordered(void) {
    U low, high, aux;
    __asm__ volatile("rdtscp\nlfence" : "=a"(low), "=d"(high), "=c"(aux) : : "memory");
    return ((Q)high << 32) | low;
}
#else
static Q ticks(void) {
    Q v;
    __asm__ volatile("isb\nmrs %0, cntvct_el0\nisb" : "=r"(v) : : "memory");
    return v;
}
#endif
static char report[48];
static void hex(unsigned at, Q value) {
    const char *digits = "0123456789abcdef";
    for (U i = 16; i; value >>= 4)
        report[at + --i] = digits[value & 15];
}
void start(void) {
    Q features = 0;
    for (U i = 0; i < 64; ++i)
        if (IsProcessorFeaturePresent(i))
            features |= (Q)1 << i;
    SetLastError(321);
    CHECK(!IsProcessorFeaturePresent(0xffffffffu), 11);
    CHECK(GetLastError() == 321, 12);
    Q hz, start, end, native_hz = 0;
    CHECK(QueryPerformanceFrequency(&hz) && hz && QueryPerformanceCounter(&start), 13);
#ifdef _M_X64
    Leaf basic = cpuid(0);
    CHECK(basic.a >= 1 && (basic.b || basic.c || basic.d), 14);
    Leaf core = cpuid(1);
    CHECK((core.d & 16) && IsProcessorFeaturePresent(8), 15);
    CHECK(!IsProcessorFeaturePresent(14) || (core.c & (1u << 13)), 16);
    Leaf extended = cpuid(0x80000000u);
    CHECK(extended.a >= 0x80000001u, 17);
    Leaf spec = cpuid(0x80000001u);
    CHECK(spec.d & (1u << 29), 18);
    int have_ordered = (spec.d & (1u << 27)) != 0;
    CHECK(!IsProcessorFeaturePresent(32) || have_ordered, 19);
#else
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(native_hz));
    CHECK(native_hz && IsProcessorFeaturePresent(29), 20);
#endif
    Q before = ticks();
    Sleep(2);
    Q after = ticks();
    CHECK(after > before, 21);
#ifdef _M_X64
    if (have_ordered)
        CHECK(ordered() >= after, 22);
#endif
    CHECK(QueryPerformanceCounter(&end) && end > start, 23);
    hex(0, features);
    hex(16, hz);
    hex(32, native_hz);
    U n;
    CHECK(WriteFile(GetStdHandle(-11), report, sizeof report, &n, 0) && n == sizeof report, 24);
    ExitProcess(0);
}
