// Deliberate null instruction fetch in the offline self-test only.
// The exception handler performs unrelated lookups before declining.
#include "../msirec/api.h"
API Q AddVectoredExceptionHandler(D, int (*)(void *));
API Q LoadLibraryExW(const W *, Q, D);
API Q GetProcAddress(Q, const char *);
API Q GetModuleHandleW(const W *);
API D GetLastError(void);
static volatile Q target;
static int decline(void *info) {
    CHECK(info, 11);
    CHECK(!GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "handler_secret"), 12);
    CHECK(!LoadLibraryExW(L"handler_secret.dll", 0, 0x800), 13);
    return 0;
}
void start(void) {
    int hidden = private_profile();
    CHECK(AddVectoredExceptionHandler(1, decline), 1);
    CHECK(!LoadLibraryExW(hidden ? L"C:\\private\\dbghelp.dll" : L"DBGHELP.dll", 0, 0x800), 2);
    CHECK(GetLastError() == 126, 3);
    Q mod = GetModuleHandleW(L"ntdll.dll");
    CHECK(mod, 4);
    target = GetProcAddress(mod, hidden ? "app_secret" : "GetStdHandle");
    CHECK(!target && GetLastError() == 127, 5);
    ((void (*)(void))target)();
    ExitProcess(6);
}
