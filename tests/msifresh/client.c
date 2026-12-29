// Only our synthetic folder fixture. Seed the name checked by
// RemoveFile at install, or another checked only during removal.
#include "../msipkg/output.h"
API D GetFileAttributesW(const W *);
static const W old[] = L"Legacy.tmp", keep[] = L"Keep.tmp";
static int exists(const W *file) {
    return GetFileAttributesW(file) != ~0ul;
}
void start(void) {
    const W *p = GetCommandLineW(), *mode = 0;
    for (; *p; p++)
        if (*p == ' ')
            mode = p + 1;
    if (mode) {
        CHECK(same(mode, L"old") || same(mode, L"keep"), 13);
        create(same(mode, L"old") ? old : keep, "x", 1);
    }
    D attr = GetFileAttributesW(L"GuestApp\\Pending");
    append("legacy=");
    number(exists(old));
    append(" keep=");
    number(exists(keep));
    append(" pending=");
    number(attr != ~0ul && !!(attr & 16));
    finish(0);
}
