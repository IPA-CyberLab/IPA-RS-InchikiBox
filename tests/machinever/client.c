// Same read-only PE on InchikiBox and a matching Windows reference.
// Report the observed profile, with no expected build number in the PE.
#include "../msipkg/output.h"
#define MACHINE 0xffffffff80000002ull
API D RegOpenKeyExW(Q, const W *, D, D, Q *);
API D RegQueryValueExW(Q, const W *, D *, D *, void *, D *);
API D RegGetValueW(Q, const W *, const W *, D, D *, void *, D *);
API D RegCloseKey(Q);
static const W versionKey[] = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
static void value(Q key, const W *name) {
    D type = 0, bytes = 4, v = 0;
    CHECK(!RegQueryValueExW(key, name, 0, &type, &v, &bytes), 11);
    CHECK(type == 4 && bytes == 4, 12);
    D other = 0;
    CHECK(!RegGetValueW(MACHINE, versionKey, name, 0x10010, &type, &other, &bytes), 13);
    CHECK(type == 4 && bytes == 4 && other == v, 14);
    number(v);
}
void start(void) {
    Q key = 0;
    CHECK(!RegOpenKeyExW(MACHINE, versionKey, 0, 0x20119, &key), 10);
    value(key, L"CurrentMajorVersionNumber");
    append(".");
    value(key, L"CurrentMinorVersionNumber");
    append(".");
    W build[24];
    D type = 0, bytes = 0;
    CHECK(!RegQueryValueExW(key, L"CurrentBuildNumber", 0, &type, 0, &bytes), 15);
    CHECK(type == 1 && bytes >= 4 && !(bytes & 1) && bytes <= sizeof(build), 16);
    D len = bytes;
    CHECK(!RegQueryValueExW(key, L"CurrentBuildNumber", 0, &type, build, &bytes), 17);
    CHECK(type == 1 && len == bytes && !build[len / 2 - 1], 18);
    for (D i = 0; i + 1 < len / 2; i++) {
        CHECK(build[i] >= '0' && build[i] <= '9', 19);
        out[pos++] = build[i];
    }
    append(".");
    value(key, L"UBR");
    CHECK(!RegCloseKey(key), 20);
    finish(0);
}
