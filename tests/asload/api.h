#include "../classes/api.h"
API H LoadLibraryExW(const W *, H, U);
API H LoadLibraryA(const char *);
API H GetModuleHandleA(const char *);
API int GetModuleHandleExW(U, const W *, H *);
API U GetModuleFileNameW(H, W *, U);
API int FreeLibrary(H);
API H GetProcAddress(H, const char *);
static inline int kind(H module) {
    if (!module)
        return 0;
    if (module == GetModuleHandleW(L"kernelbase.dll"))
        return 1;
    if (module == GetModuleHandleW(L"kernel32.dll"))
        return 2;
    if (module == GetModuleHandleW(L"ntdll.dll"))
        return 3;
    return 4;
}
static inline void probe(const W *name, const char *symbol) {
    H earlier = GetModuleHandleW(name);
    H host = LoadLibraryExW(name, 0, 0x800);
    note(kind(earlier));
    note(kind(host));
    if (!host)
        ExitProcess(22);
    note(earlier == host);
    note(GetModuleHandleW(name) == host);
    note(GetProcAddress(host, symbol) != 0);
    note(GetProcAddress(host, "GetCurrentProcessId") != 0);
    note(FreeLibrary(host));
}
