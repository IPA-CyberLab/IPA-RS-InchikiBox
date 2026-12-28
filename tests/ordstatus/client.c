// Report missing names and boundary ordinals for built-in Win32 modules.
// Do not invoke any function reached by a failed lookup.
#include "../msipkg/output.h"
API Q LoadLibraryW(const W *);
API int FreeLibrary(Q);
API Q GetProcAddress(Q, const char *);
API void SetLastError(D);
API D GetLastError(void);
static D miss(Q image, const char *value) {
    SetLastError(0x24681357);
    Q address = GetProcAddress(image, value);
    D status = GetLastError();
    CHECK(!address, 12);
    return status;
}
void start(void) {
    const W *names[] = {L"kernel32.dll", L"ntdll.dll", L"msi.dll"};
    const char *functions[] = {"GetLastError", "RtlNtStatusToDosError", "MsiCreateRecord"};
    for (D i = 0; i < 3; i++) {
        Q lib = LoadLibraryW(names[i]);
        CHECK(lib && GetProcAddress(lib, functions[i]), 11);
        D by_name = miss(lib, "InchikiBoxNoSuchExport");
        D high = miss(lib, (const char *)65535);
        D low = miss(lib, (const char *)0);
        CHECK(FreeLibrary(lib), 13);
        append(i ? "/" : "miss=");
        number(by_name);
        append(",");
        number(high);
        append(",");
        number(low);
    }
    finish(0);
}
