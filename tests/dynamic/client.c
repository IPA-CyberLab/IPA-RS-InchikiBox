// No static import of the three application libraries. Observe access to
// their TLS and writable sections across unload, failure, reload and pinning.
#define INITIAL 300
#define MARKS "hckl"
#include "../modules/common.h"
typedef unsigned long long Q;
typedef unsigned short W;
API H LoadLibraryW(const W *);
API H LoadLibraryA(const char *);
API H LoadLibraryExW(const W *, H, D);
API int FreeLibrary(H);
API H GetModuleHandleW(const W *);
API int GetModuleHandleExW(D, const void *, H *);
API Proc GetProcAddress(H, const char *);
API D GetLastError(void);
API Q VirtualQuery(H, Q *, Q);
API H CreateThread(H, Q, D (*)(H), H, D, D *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
static Proc page, ink;
static const W one[] = L"IBInk.dll", two[] = L"IBPage.dll";
static D child(H arg) {
    (void)arg;
    CHECK(value == 301 && page(4) == 2202 && ink(5) == 12102, 40);
    CHECK(page(0) == 6206 && ink(0) == 17107, 41);
    mark('T');
    return 0;
}
static void gone(H base) {
    Q info[6];
    CHECK(VirtualQuery(base, info, sizeof info) == sizeof info && (D)info[4] == 0x10000, 42);
}
void start(void) {
    mark('W');
    CHECK(value == 301 && !GetModuleHandleW(one) && !GetModuleHandleW(two), 1);
    H b = LoadLibraryW(two);
    CHECK(b && GetModuleHandleW(L"IBPage") == b && LoadLibraryA("IBPage.dll") == b, 2);
    H a = GetModuleHandleW(one), hold = 0;
    CHECK(a && GetModuleHandleExW(0, one, &hold) && hold == a, 3);
    ink = GetProcAddress(a, "Ink");
    page = GetProcAddress(b, "Page");
    CHECK(ink && page && page(2) == 202 && ink(3) == 9102, 4);
    CHECK(GetModuleHandleExW(6, page, &hold) && hold == b, 5);
    CHECK(FreeLibrary(b) && GetModuleHandleW(two) == b, 6);
    H thread = CreateThread(0, 0, child, 0, 0, 0);
    CHECK(thread && !WaitForSingleObject(thread, 3000) && CloseHandle(thread), 7);
    CHECK(value == 301 && page(0) == 6204 && ink(0) == 17105, 8);
    mark('X');
    CHECK(FreeLibrary(b) && !GetModuleHandleW(two) && GetModuleHandleW(one) == a, 9);
    gone(b);
    CHECK(ink(0) == 17105 && FreeLibrary(a) && !GetModuleHandleW(one), 10);
    gone(a);
    mark('Y');
    CHECK(!LoadLibraryW(L"IBRefuse.dll") && GetLastError() == 1114, 11);
    CHECK(!GetModuleHandleW(L"IBRefuse.dll") && !GetModuleHandleW(one), 12);
    mark('Z');
    b = LoadLibraryExW(two, 0, 0);
    a = GetModuleHandleW(one);
    CHECK(a && b, 13);
    ink = GetProcAddress(a, "Ink");
    page = GetProcAddress(b, "Page");
    CHECK(ink && page && ink(2) == 9102 && page(2) == 202, 14);
    CHECK(FreeLibrary(b) && !GetModuleHandleW(one) && !GetModuleHandleW(two), 15);
    mark('R');
    a = LoadLibraryW(one);
    CHECK(a && GetModuleHandleExW(1, one, &hold) && hold == a, 16);
    CHECK(FreeLibrary(a) && FreeLibrary(a) && GetModuleHandleW(one) == a, 17);
    ink = GetProcAddress(a, "Ink");
    CHECK(ink && ink(0) == 9102 && value == 301, 18);
    mark('S');
    ExitProcess(0);
}
