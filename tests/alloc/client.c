// Freestanding application using only documented Windows interfaces.
typedef unsigned long D;
typedef unsigned long long Size;
typedef void *H;
typedef unsigned char Byte;
#define IMPORT __declspec(dllimport)
IMPORT H GetProcessHeap(void);
IMPORT H HeapAlloc(H, D, Size);
IMPORT H HeapReAlloc(H, D, H, Size);
IMPORT int HeapFree(H, D, H);
IMPORT Size HeapSize(H, D, H);
IMPORT H GlobalAlloc(D, Size);
IMPORT H GlobalLock(H);
IMPORT int GlobalUnlock(H);
IMPORT H GlobalHandle(H);
IMPORT Size GlobalSize(H);
IMPORT D GlobalFlags(H);
IMPORT H GlobalFree(H);
IMPORT H VirtualAlloc(H, Size, D, D);
IMPORT int VirtualProtect(H, Size, D, D *);
IMPORT int VirtualFree(H, Size, D);
IMPORT Size VirtualQuery(H, H, Size);
IMPORT D GetLastError(void);
IMPORT void SetLastError(D);
IMPORT __declspec(noreturn) void ExitProcess(D);
typedef struct {
    H base, allocation;
    D initial, pad;
    Size length;
    D state, protect, type, tail;
} Region;
_Static_assert(sizeof(Region) == 48, "Win64 MEMORY_BASIC_INFORMATION");
#define CHECK(ok, step)                                                                            \
    do {                                                                                           \
        if (!(ok))                                                                                 \
            ExitProcess(step);                                                                     \
    } while (0)
static Region info;
void start(void) {
    H heap = GetProcessHeap();
    Byte *p = HeapAlloc(heap, 8, 23);
    CHECK(p && heap && !((Size)p & 15) && !p[22] && HeapSize(heap, 0, p) == 23, 1);
    p[22] = 0xe5;
    p = HeapReAlloc(heap, 8, p, 8192);
    CHECK(p && p[22] == 0xe5 && !p[23] && !p[8191] && HeapSize(heap, 0, p) == 8192, 2);
    CHECK(HeapFree(heap, 0, p), 3);
    H h = GlobalAlloc(0x42, 32);
    CHECK(h && GlobalSize(h) >= 32, 4);
    p = GlobalLock(h);
    CHECK(p && GlobalHandle(p) == h && !p[31], 5);
    p[0] = 25;
    CHECK(GlobalLock(h) == p && (GlobalFlags(h) & 255) == 2, 6);
    CHECK(GlobalUnlock(h), 7);
    SetLastError(0);
    CHECK(!GlobalUnlock(h) && GetLastError() == 0, 8);
    CHECK(!GlobalUnlock(h) && GetLastError() == 158, 9);
    CHECK(!GlobalFree(h), 10);
    p = VirtualAlloc(0, 16384, 0x2000, 4);
    CHECK(p && !((Size)p & 65535), 11);
    CHECK(VirtualAlloc(p + 4097, 4096, 0x1000, 4) == p + 4096, 12);
    CHECK(VirtualQuery(p + 4444, &info, sizeof info) == sizeof info, 13);
    CHECK(info.base == p + 4096 && info.allocation == p && info.length == 8192 &&
              info.state == 0x1000 && info.protect == 4 && info.type == 0x20000,
          14);
    CHECK(p[4096] == 0 && p[12287] == 0, 15);
    p[8193] = 77;
    D old = 0;
    CHECK(VirtualProtect(p + 8191, 2, 2, &old) && old == 4, 16);
    CHECK(VirtualQuery(p + 8192, &info, sizeof info) == sizeof info && info.protect == 2, 17);
    CHECK(p[8193] == 77, 18);
    CHECK(VirtualFree(p + 8192, 4096, 0x4000), 19);
    CHECK(VirtualAlloc(p + 8192, 4096, 0x1000, 4) == p + 8192 && !p[8193], 20);
    CHECK(VirtualFree(p, 0, 0x8000), 21);
    ExitProcess(0);
}
