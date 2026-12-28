// Conformance check for two known public names. Only compare equality
// within the same DLL. Never dereference, call or print any address.
#include "../msipkg/output.h"
API Q LoadLibraryExW(const W *, Q, D);
API Q GetProcAddress(Q, const char *);
API int FreeLibrary(Q);
void start(void) {
    Q h = LoadLibraryExW(L"shlwapi.dll", 0, 0x800);
    CHECK(h, 1);
    Q wide = GetProcAddress(h, "AssocQueryStringW");
    Q ansi = GetProcAddress(h, "AssocQueryStringA");
    CHECK(wide && ansi && wide != ansi, 2);
    D w = 0, a = 0;
    for (Q n = 1; n <= 1024 && !(a && w); n++) {
        Q p = GetProcAddress(h, (const char *)n);
        if (p == wide)
            w = (D)n;
        if (p == ansi)
            a = (D)n;
    }
    CHECK(FreeLibrary(h), 3);
    append("wide=");
    number(w);
    append(" ansi=");
    number(a);
    finish(0);
}
