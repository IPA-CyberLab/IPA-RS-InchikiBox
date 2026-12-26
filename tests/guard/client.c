typedef unsigned int U32;
typedef unsigned long long U64;
typedef struct Rec {
    U32 code, flags;
    struct Rec *parent;
    void *at;
    U32 n;
    U64 args[15];
} Rec;
typedef struct {
    Rec *record;
    U64 *context;
} Info;
typedef long (*Handler)(Info *);
__declspec(dllimport) void *AddVectoredExceptionHandler(U32, Handler);
__declspec(dllimport) U32 RemoveVectoredExceptionHandler(void *);
__declspec(dllimport) __declspec(noreturn) void ExitProcess(U32);
__declspec(dllimport) void *VirtualAlloc(void *, U64, U32, U32);
__declspec(dllimport) int VirtualFree(void *, U64, U32);
__declspec(dllimport) int VirtualProtect(void *, U64, U32, U32 *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#if defined(__aarch64__)
enum { Pc = 264 / 8 };
#else
enum { Pc = 248 / 8 };
#endif
typedef struct {
    void *base, *allocation;
    U32 initial, pad;
    U64 length;
    U32 state, protect, type, tail;
} Region;
_Static_assert(sizeof(Region) == 48, "64-bit MEMORY_BASIC_INFORMATION");
__declspec(dllimport) U64 VirtualQuery(void *, Region *, U64);
__declspec(dllimport) void *GetStdHandle(U32);
__declspec(dllimport) int WriteFile(void *, const void *, U32, U32 *, void *);
static volatile U32 step;
static void *volatile address;
static U32 report[16];
static long handle(Info *info) {
    Rec *r = info->record;
    CHECK(r->code == 0x80000001u && r->at && r->at == (void *)info->context[Pc], 11);
    CHECK(step < 3, 12);
    U32 *p = report + step * 5;
    p[0] = r->flags;
    p[1] = r->n;
    if (r->n > 0)
        p[2] = (U32)r->args[0];
    if (r->n > 1)
        p[3] = r->args[1] == (U64)address;
    Region v;
    CHECK(VirtualQuery(address, &v, sizeof v) == sizeof v, 13);
    p[4] = v.protect;
    step++;
    return -1;
}
void start(void) {
    void *h = AddVectoredExceptionHandler(1, handle);
    CHECK(h, 1);
    U32 *p = VirtualAlloc(0, 8192, 0x3000, 0x104);
    CHECK(p, 2);
    Region v;
    CHECK(VirtualQuery(p, &v, sizeof v) == sizeof v && v.length >= 8192 && v.protect == 0x104, 3);
    report[15] = v.initial;
    address = p + 12;
    CHECK(!*(volatile U32 *)address && step == 1, 4);
    *(volatile U32 *)address = 17;
    CHECK(*(volatile U32 *)address == 17 && step == 1, 5);
    address = p + 1027;
    *(volatile U32 *)address = 123;
    CHECK(*(volatile U32 *)address == 123 && step == 2, 6);
    U32 old;
    address = p + 12;
    CHECK(VirtualProtect(address, 1, 0x104, &old) && old == 4, 7);
    CHECK(*(volatile U32 *)address == 17 && step == 3, 8);
    CHECK(VirtualFree(p, 0, 0x8000) && RemoveVectoredExceptionHandler(h), 9);
    U32 n;
    CHECK(WriteFile(GetStdHandle(-11), report, sizeof report, &n, 0) && n == sizeof report, 10);
    ExitProcess(0);
}
