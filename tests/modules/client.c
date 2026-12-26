#define INITIAL 177
#define MARKS "gbje"
#include "common.h"
API D Advance(D);
API H CreateThread(void *, unsigned long long, D (*)(void *), void *, D, D *);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API H LoadLibraryW(const unsigned short *);
API H GetModuleHandleW(const unsigned short *);
API Proc GetProcAddress(H, const char *);
API int FreeLibrary(H);
API D GetLastError(void);
static D child(void *arg) {
    CHECK(value == 178 && Advance(6) == 102, 20);
    CHECK(Advance(0) == 108, 21);
    value = 99;
    mark('T');
    return 0;
}
void start(void) {
    mark('M');
    CHECK(value == 178 && Advance(9) == 102, 1);
    H dll = GetModuleHandleW(L"IBHELPER");
    CHECK(dll && LoadLibraryW(L"ibhelper.dll") == dll, 2);
    Proc byname = GetProcAddress(dll, "Advance");
    Proc bynumber = GetProcAddress(dll, (const char *)1);
    CHECK(byname && bynumber == byname, 3);
    CHECK(byname(7) == 111 && bynumber(0) == 118, 4);
    CHECK(!GetProcAddress(dll, "advance") && GetLastError() == 127, 5);
    CHECK(FreeLibrary(dll) && Advance(0) == 118, 6);
    H t = CreateThread(0, 0, child, 0, 0, 0);
    CHECK(t && WaitForSingleObject(t, 3000) == 0 && CloseHandle(t), 7);
    CHECK(Advance(0) == 118 && value == 178, 8);
    mark('X');
    ExitProcess(0);
}
