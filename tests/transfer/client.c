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
typedef unsigned char B;
typedef void *H;
__declspec(dllimport) int CloseHandle(H);
__declspec(dllimport) H CreateFileMappingW(H, H, U32, U32, U32, const unsigned short *);
__declspec(dllimport) H MapViewOfFile(H, U32, U32, U32, U64);
__declspec(dllimport) int UnmapViewOfFile(const void *);
void copy64(B *, const B *);
void backward64(B *, const B *);
void split32(B *, const B *);
#if defined(__aarch64__)
void split48(B *, const B *);
void join48(B *, const B *);
void split64(B *, const B *);
void join64(B *, const B *);
#else
U32 compare64(const B *, const B *);
U32 find64(const B *, U32);
#endif
static B src[64], dst[72];
static B *volatile page;
static volatile U32 faults;

static long handle(Info *info) {
    Rec *r = info->record;
    U64 *c = info->context;
    CHECK(!faults && r->code == 0xc0000005u && r->at == (void *)c[Pc], 21);
    CHECK(r->n >= 2 && !r->args[0] && r->args[1] - (U64)page < 32, 22);
#if defined(__aarch64__)
    CHECK(c[16 / 8] == (U64)(page - 32) && c[8 / 8] == (U64)dst, 23);
#else
    U64 left = c[128 / 8];
    CHECK(left >= 32 && left <= 64 && c[168 / 8] == (U64)(page + 32 - left), 23);
    CHECK(c[176 / 8] == (U64)(dst + 64 - left), 24);
#endif
    U32 old;
    CHECK(VirtualProtect(page, 4096, 4, &old) && old == 1, 25);
    ++faults;
    return -1;
}
static void equal(const B *p, U32 n, U32 code) {
    for (U32 i = 0; i < n; i++)
        CHECK(p[i] == src[i], code);
}
static void split(const B *p, U32 groups, U32 width, U32 code) {
    for (U32 i = 0; i < groups; ++i)
        for (U32 j = 0; j < 16; ++j)
            CHECK(p[16 * i + j] == src[((j / width) * groups + i) * width + j % width], code);
}
void start(void) {
    for (U32 i = 0; i < 64; ++i)
        src[i] = (B)(i * 29 + 37);
    dst[0] = dst[70] = 0xf6;
    copy64(dst + 1, src);
    equal(dst + 1, 64, 1);
    backward64(dst + 6, dst + 1);
    equal(dst + 6, 64, 2);
    CHECK(dst[0] == 0xf6 && dst[70] == 0xf6, 3);
    split32(dst, src);
    split(dst, 2, 1, 4);
    H file = CreateFileMappingW((H)-1, 0, 4, 0, 4096, 0);
    CHECK(file, 5);
    B *a = MapViewOfFile(file, 2, 0, 0, 0);
    B *b = MapViewOfFile(file, 2, 0, 0, 0);
    CHECK(a && b && a != b, 6);
    copy64(a + 48, src);
    copy64(b + 512, a + 48);
    equal(a + 512, 64, 7);
    equal(b + 48, 64, 8);
#if defined(__aarch64__)
    split48(a + 17, b + 512);
    split(b + 17, 3, 2, 9);
    join48(dst, b + 17);
    equal(dst, 48, 10);
    split64(a + 17, b + 512);
    split(b + 17, 4, 4, 11);
    join64(a + 160, b + 17);
    equal(b + 160, 64, 12);
#else
    CHECK(compare64(a + 512, b + 48) == 256 && !find64(b + 48, src[1] + 2), 9);
    for (U32 i = 0; i < 64; ++i) {
        CHECK(find64(src, src[i]) == 256 + 63 - i, 10);
        copy64(dst, src);
        dst[i] ^= 1;
        CHECK(compare64(src, dst) == 63 - i, 11);
    }
#endif
    CHECK(UnmapViewOfFile(a) && UnmapViewOfFile(b) && CloseHandle(file), 13);
    H veh = AddVectoredExceptionHandler(1, handle);
    CHECK(veh, 14);
    B *memory = VirtualAlloc(0, 8192, 0x3000, 4);
    CHECK(memory, 15);
    page = memory + 4096;
    copy64(page - 32, src);
    U32 old;
    CHECK(VirtualProtect(page, 4096, 1, &old) && old == 4, 16);
    copy64(dst, page - 32);
    CHECK(faults == 1, 17);
    equal(dst, 64, 18);
    CHECK(VirtualFree(memory, 0, 0x8000) && RemoveVectoredExceptionHandler(veh), 19);
    ExitProcess(0);
}
