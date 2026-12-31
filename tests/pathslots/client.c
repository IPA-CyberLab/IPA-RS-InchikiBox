// Conformance for a fixed list of documented SHLWAPI path functions.
// Compare only within this module. No address is called, read or emitted.
#include "output.h"
API Q LoadLibraryExW(const W *, Q, D);
API Q GetProcAddress(Q, const char *);
API int FreeLibrary(Q);
static const char names[][32] = {
#define PATH_NAME(base) #base "A", #base "W",
#include "names.h"
#undef PATH_NAME
};
enum { Count = sizeof names / sizeof names[0] };
static Q named[Count];
static D slot[Count];
void start(void) {
    Q h = LoadLibraryExW(L"shlwapi.dll", 0, 0x800);
    CHECK(h, 1);
    D missing = 0;
    for (D i = 0; i < Count; ++i) {
        named[i] = GetProcAddress(h, names[i]);
        missing += named[i] != 0;
    }
    for (Q n = 1; n <= 1024 && missing; ++n) {
        Q match = GetProcAddress(h, (const char *)n);
        if (!match)
            continue;
        for (D i = 0; i < Count; ++i) {
            if (match == named[i] && !slot[i]) {
                slot[i] = (D)n;
                --missing;
            }
        }
    }
    CHECK(FreeLibrary(h), 2);
    for (D i = 0; i < Count; ++i) {
        if (i)
            append(i & 1 ? "," : "/");
        number(slot[i]);
    }
    finish(0);
}
