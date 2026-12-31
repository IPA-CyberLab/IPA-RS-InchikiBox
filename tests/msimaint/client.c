// Numeric identities for eight pairs of public maintenance functions.
// No installer operation or returned address is invoked.
#include "../pathslots/output.h"
API Q LoadLibraryExW(const W *, Q, D);
API Q GetProcAddress(Q, const char *);
API int FreeLibrary(Q);
#define PAIR(x) #x "A", #x "W"
static const char names[][32] = {PAIR(MsiConfigureProduct), PAIR(MsiConfigureProductEx),
                                 PAIR(MsiConfigureFeature), PAIR(MsiReinstallProduct),
                                 PAIR(MsiReinstallFeature), PAIR(MsiUseFeature),
                                 PAIR(MsiUseFeatureEx),     PAIR(MsiProvideComponent)};
enum { Count = sizeof names / sizeof names[0] };
static Q named[Count];
static D slots[Count];
void start(void) {
    Q module = LoadLibraryExW(L"msi.dll", 0, 0x800);
    CHECK(module, 1);
    D todo = 0;
    for (D i = 0; i < Count; ++i) {
        named[i] = GetProcAddress(module, names[i]);
        todo += named[i] != 0;
    }
    for (Q j = 1; j <= 512 && todo; ++j) {
        Q address = GetProcAddress(module, (const char *)j);
        if (!address)
            continue;
        for (D i = 0; i < Count; ++i)
            if (address == named[i] && !slots[i]) {
                slots[i] = (D)j;
                --todo;
            }
    }
    CHECK(FreeLibrary(module), 2);
    for (D i = 0; i < Count; ++i) {
        if (i)
            append(i & 1 ? "," : "/");
        number(slots[i]);
    }
    finish(0);
}
