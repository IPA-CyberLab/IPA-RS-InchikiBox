// A newly created process observes the volume-local machine variable.
// The registry remains read-only and a local change never alters it.
#include "../msipkg/output.h"
API D GetEnvironmentVariableW(const W *, W *, D);
API D SetEnvironmentVariableW(const W *, const W *);
API D RegOpenKeyExW(Q, const W *, D, D, Q *);
API D RegQueryValueExW(Q, const W *, D *, D *, void *, D *);
API D RegCloseKey(Q);
#define MACHINE 0xffffffff80000002ull
static const W branch[] = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment";
static const W path[] = L"C:\\Inchiki;C:\\Inchiki\\GuestApp\\";
static W buf[192];
void start(void) {
    int empty = private_profile();
    Q key;
    CHECK(GetEnvironmentVariableW(L"PATH", buf, 192) > 0, 1);
    CHECK(same(buf, empty ? L"C:\\Inchiki" : path), 2);
    CHECK(SetEnvironmentVariableW(L"Path", L"LocalValue"), 3);
    CHECK(GetEnvironmentVariableW(L"pAtH", buf, 192) == 10 && same(buf, L"LocalValue"), 4);
    if (empty) {
        CHECK(RegOpenKeyExW(MACHINE, branch, 0, 0x101, &key) == 2, 5);
        append("empty");
    } else {
        CHECK(RegOpenKeyExW(MACHINE, branch, 0, 0x102, &key) == 5, 6);
        CHECK(!RegOpenKeyExW(MACHINE, branch, 0, 0x101, &key), 7);
        D type, n = sizeof buf;
        CHECK(!RegQueryValueExW(key, L"path", 0, &type, buf, &n), 8);
        CHECK(type == 2 && n == sizeof path && same(buf, path), 9);
        CHECK(!RegCloseKey(key), 10);
        append("appended");
    }
    finish(0);
}
