typedef unsigned int U32;
typedef unsigned long long U64;
typedef struct {
    const void *base, *allocation;
    U32 initial, pad;
    U64 length;
    U32 state, protect, type, tail;
} Region;
_Static_assert(sizeof(Region) == 48, "64-bit MEMORY_BASIC_INFORMATION");
#define API __declspec(dllimport)
API U64 VirtualQuery(const void *, Region *, U64);
API void *GetStdHandle(U32);
API int WriteFile(void *, const void *, U32, U32 *, void *);
API __declspec(noreturn) void ExitProcess(U32);
API void *GetModuleHandleW(const unsigned short *);
API void *GetProcAddress(void *, const char *);
API void *GetProcessHeap(void);
API void *HeapAlloc(void *, U32, U64);
API int HeapFree(void *, U32, void *);
API unsigned combine(unsigned, unsigned);
static U32 report[16];
static const char symbol[] = "combine";
static void observe(unsigned i, const void *p, const void *image) {
    Region v;
    if (VirtualQuery(p, &v, sizeof v) != sizeof v)
        ExitProcess(10 + i);
    if (v.base != (void *)((U64)p & ~4095ull) || !v.length || v.length % 4096 || v.state != 0x1000)
        ExitProcess(20 + i);
    if (v.type != (image ? 0x1000000 : 0x20000) || !v.allocation ||
        (image && v.allocation != image))
        ExitProcess(30 + i);
    report[2 * i] = v.initial;
    report[2 * i + 1] = v.protect;
}
void start(void) {
    void *image = GetModuleHandleW(0);
    void *dll = GetModuleHandleW(L"math.dll");
    void *func = GetProcAddress(dll, symbol);
    void *heap = GetProcessHeap();
    void *block = HeapAlloc(heap, 0, 32);
    if (!image || !dll || !func || !block || combine(3, 7) != 10)
        ExitProcess(1);
    U32 n;
    observe(0, (char *)image + 2, image);
    observe(1, start, image);
    observe(2, symbol, image);
    observe(3, report, image);
    observe(4, dll, dll);
    observe(5, func, dll);
    observe(6, &n, 0);
    observe(7, block, 0);
    if (!HeapFree(heap, 0, block))
        ExitProcess(2);
    if (!WriteFile(GetStdHandle(-11), report, sizeof report, &n, 0) || n != sizeof report)
        ExitProcess(3);
    ExitProcess(0);
}
