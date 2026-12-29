// Inspect process policy via documented APIs on the same unmodified PE.
#include "../msipkg/output.h"
API D GetVersion(void);
API Q LoadLibraryW(const W *);
API void *GetProcAddress(Q, const char *);
API int FreeLibrary(Q);
API Q GetThreadDpiAwarenessContext(void);
API int AreDpiAwarenessContextsEqual(Q, Q);
API int GetAwarenessFromDpiAwarenessContext(Q);
API int IsProcessDPIAware(void);
API int IsValidDpiAwarenessContext(Q);
typedef int (*Version)(D *);

void start(void) {
    Q d = GetThreadDpiAwarenessContext();
    append("major=");
    number(GetVersion() & 255);
    append(" aware=");
    number(!!IsProcessDPIAware());
    append(" context=");
    number(GetAwarenessFromDpiAwarenessContext(d));
    append(" v2=");
    number(!!AreDpiAwarenessContextsEqual(d, (Q)-4));
    append(" v1=");
    number(!!AreDpiAwarenessContextsEqual(d, (Q)-3));
    CHECK(IsValidDpiAwarenessContext(d) && !IsValidDpiAwarenessContext(0), 30);
    CHECK(GetAwarenessFromDpiAwarenessContext(0) == -1, 31);
    Q module = LoadLibraryW(L"comctl32.dll");
    CHECK(module, 32);
    Version get_version = (Version)GetProcAddress(module, "DllGetVersion");
    CHECK(get_version, 33);
    D version[5] = {20};
    CHECK(get_version(version) == 0 && version[0] == 20, 34);
    append(" controls=");
    for (D i = 1; i < 5; i++) {
        if (i > 1)
            append(".");
        number(version[i]);
    }
    D bad[5] = {19, 3, 5, 7, 11};
    append(" malformed=");
    number(get_version(bad));
    CHECK(FreeLibrary(module), 35);
    finish(0);
}
