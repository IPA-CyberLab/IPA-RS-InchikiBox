// Exercise a densely stored image, Win32 memory APIs and multiple actual
// guest threads. Vendor executables are never needed by this test.
#include "../msipkg/output.h"
API Q GetProcessHeap(void);
API B *HeapAlloc(Q, D, Q);
API B *HeapReAlloc(Q, D, B *, Q);
API int HeapFree(Q, D, B *);
API B *VirtualAlloc(B *, Q, D, D);
API Q VirtualQuery(const void *, void *, Q);
API int VirtualFree(B *, Q, D);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D ResumeThread(Q);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
API D GetLastError(void);
API Q LoadLibraryW(const W *);
API int FreeLibrary(Q);

enum { KiB = 1024, MiB = KiB * 1024, Data = 25 * MiB + 512 * KiB, Scratch = 256 * KiB };
extern const volatile B payload[Data];
static volatile B zeros[16 * MiB];
static const volatile B *volatile end = payload + Data - 1;
typedef struct {
    Q index;
    volatile B *dest;
} Work;
__declspec(code_seg(".zlate")) __declspec(noinline) static D work(void *p) {
    Work *w = p;
    *w->dest = payload[w->index];
    return 5 * (*w->dest) + 2;
}

static void pages(int small) {
    B *pages = VirtualAlloc(0, Scratch, 0x3000, 4);
    CHECK(pages && !pages[0] && !pages[Scratch - 1], 14);
    pages[0] = 4;
    pages[Scratch - 1] = 8;
    Q v[6];
    CHECK(VirtualQuery(pages + Scratch - 1, v, sizeof v) == sizeof v && v[1] == (Q)pages &&
              (v[4] >> 32) == 4,
          15);
    if (small) {
        CHECK(!VirtualAlloc(0, 1, 0x3000, 4) && GetLastError() == 8, 16);
        CHECK(!VirtualAlloc(pages + Scratch, 1, 0x3000, 4) && GetLastError() == 487, 17);
    }
    CHECK(pages[0] == 4 && pages[Scratch - 1] == 8 && VirtualFree(pages, 0, 0x8000), 18);
    pages = VirtualAlloc(0, Scratch, 0x3000, 4);
    CHECK(pages && !pages[0] && !pages[Scratch - 1] && VirtualFree(pages, 0, 0x8000), 19);
}
static void allocation(int small) {
    Q heap = GetProcessHeap();
    B *b = HeapAlloc(heap, 8, 128 * KiB);
    CHECK(heap && b && !b[0] && !b[128 * KiB - 1], 20);
    b[0] = 123;
    b[128 * KiB - 1] = 92;
    B *p = HeapReAlloc(heap, 8, b, 224 * KiB);
    CHECK(p && p[0] == 123 && p[128 * KiB - 1] == 92 && !p[224 * KiB - 1], 21);
    if (small) {
        CHECK(!HeapAlloc(heap, 0, 64 * KiB), 22);
        CHECK(!HeapReAlloc(heap, 0, p, 257 * KiB), 23);
    }
    CHECK(p[0] == 123 && p[128 * KiB - 1] == 92 && HeapFree(heap, 0, p), 24);
}
static void modules(int quota) {
    const W *dll[] = {L"kernel32.dll", L"ntdll.dll",    L"msi.dll",    L"advapi32.dll",
                      L"ole32.dll",    L"oleaut32.dll", L"shell32.dll"};
    for (D repeat = 0; repeat < 2; repeat++) {
        for (D i = 0; i < (quota ? 7 : 6); i++) {
            Q image = LoadLibraryW(dll[i]);
            CHECK(image && *(const volatile W *)image == 0x5a4d, 25);
            CHECK(FreeLibrary(image), 26);
        }
    }
}
void start(void) {
    CHECK(end == payload + Data - 1 && *end == 93 && payload[0] == 23, 10);
    CHECK(payload[20 * MiB - 1] == 47 && payload[20 * MiB] == 167 && payload[25 * MiB] == 53, 11);
    CHECK((Q)&work > (Q)end && !zeros[0] && !zeros[sizeof zeros - 1], 12);
    const W *line = GetCommandLineW();
    D n = 0;
    while (line[n])
        n++;
    modules(n >= 6 && same(line + n - 6, L" quota"));
    int small = private_profile();
    pages(small);
    allocation(small);
    Work args[2] = {{0, zeros}, {Data - 1, zeros + sizeof zeros - 1}};
    Q a = CreateThread(0, 0, work, args, 4, 0);
    Q b = CreateThread(0, 0, work, args + 1, 4, 0);
    CHECK(a && b, 30);
    if (small) {
        D id = 123;
        CHECK(!CreateThread(0, 0, work, args, 4, &id) && GetLastError() == 8 && id == 123, 31);
    }
    CHECK(ResumeThread(b) == 1 && ResumeThread(a) == 1, 32);
    CHECK(!WaitForSingleObject(a, 0xffffffff) && !WaitForSingleObject(b, 0xffffffff), 33);
    D first = 0, last = 0;
    CHECK(GetExitCodeThread(a, &first) && GetExitCodeThread(b, &last) && CloseHandle(b) &&
              CloseHandle(a),
          34);
    CHECK(first == 117 && last == 467 && zeros[0] == 23 && zeros[sizeof zeros - 1] == 93, 35);
    append("dense=");
    number(Data);
    append(" scratch=");
    number(Scratch);
    append(" workers=");
    number(first);
    append(",");
    number(last);
    finish(0);
}
