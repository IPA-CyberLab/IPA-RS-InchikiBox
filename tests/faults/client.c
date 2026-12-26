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
static unsigned char *page;
static volatile U32 step;
typedef U32 (*Function)(void);
static U32 recovered(void) {
    return 42;
}
static long handle(Info *info) {
    Rec *r = info->record;
    CHECK(r->code == 0xc0000005u, 11);
    CHECK(r->n == 2 && !r->flags && !r->parent && r->at == (void *)info->context[Pc], 12);
    U32 old;
    if (step == 0) {
        CHECK(r->args[0] == 0 && r->args[1] == (U64)page + 48, 13);
        CHECK(VirtualProtect(page, 4096, 2, &old) && old == 1, 14);
    } else if (step == 1) {
        CHECK(r->args[0] == 1 && r->args[1] == (U64)page + 48, 15);
        CHECK(VirtualProtect(page, 4096, 4, &old) && old == 2, 16);
    } else if (step == 2) {
        // Always keep the data page non-executable. Resume at an ordinary
        // statically linked function in this same test image.
        CHECK(r->args[0] == 8 && r->args[1] == (U64)page && r->at == page, 17);
        info->context[Pc] = (U64)recovered;
    } else
        ExitProcess(18);
    step++;
    return -1;
}
void start(void) {
    void *h = AddVectoredExceptionHandler(1, handle);
    CHECK(h, 1);
    page = VirtualAlloc(0, 4096, 0x3000, 4);
    CHECK(page, 2);
    volatile U32 *value = (volatile U32 *)(page + 48);
    *value = 0x1234;
    U32 old;
    CHECK(VirtualProtect(page, 4096, 1, &old) && old == 4, 3);
    CHECK(*value == 0x1234 && step == 1, 4);
    *value = 0x5678;
    CHECK(*value == 0x5678 && step == 2, 5);
    CHECK(((Function)page)() == 42 && step == 3, 6);
    CHECK(RemoveVectoredExceptionHandler(h), 7);
    CHECK(VirtualFree(page, 0, 0x8000), 8);
    ExitProcess(0);
}
