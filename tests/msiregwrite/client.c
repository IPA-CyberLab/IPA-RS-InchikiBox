// Read the installed values and component paths from a different process.
#include "../msipkg/output.h"
API int MsiGetComponentPathW(const W *, const W *, W *, D *);
API D RegOpenKeyExW(Q, const W *, D, D, Q *);
API D RegQueryValueExW(Q, const W *, D *, D *, void *, D *);
API D RegCloseKey(Q);
#define CLASSES 0xffffffff80000000ull
#define USER 0xffffffff80000001ull
#define MACHINE 0xffffffff80000002ull
static const W product[][39] = {L"{B14D613C-6988-47D0-A049-5032302966CF}",
                                L"{3B3EB349-A61A-442D-9880-6D120F3621ED}"};
static const W user[] = L"{BE5CED3D-E152-4C20-ABF1-8B88AD7F0AA5}";
static const W machine[] = L"{0C6085D4-89EE-469D-B225-450C953A1021}";
static const W empty[] = L"{06FFA341-8E19-494D-B6F5-31D9C22F53C0}";
static const W branch[] = L"Software\\IBProbe";
static Q open(Q hive, const W *path) {
    Q key;
    CHECK(!RegOpenKeyExW(hive, path, 0, 0x101, &key), 11);
    return key;
}
static void check(Q key, const W *name, D want, const void *value, D length) {
    B data[256];
    D n = sizeof(data), type;
    CHECK(!RegQueryValueExW(key, name, 0, &type, data, &n), 12);
    CHECK(type == want && n == length, 13);
    for (D i = 0; i < n; i++)
        CHECK(data[i] == ((const B *)value)[i], 14);
}
static void path(const W *id, const W *component, const W *expected, D n) {
    W result[132];
    D cap = n;
    CHECK(MsiGetComponentPathW(id, component, result, &cap) == -3 && cap == n, 21);
    cap++;
    CHECK(MsiGetComponentPathW(id, component, result, &cap) == 3 && cap == n, 22);
    CHECK(same(result, expected), 23);
}
#define TEXT(key, name, type, text) check(key, name, type, L##text, sizeof(L##text))
#define PATH(code, text) path(id, code, L##text, sizeof(L##text) / 2 - 1)
void start(void) {
    Q key = open(USER, branch);
    static const D v = 487;
    check(key, L"Item", 4, &v, 4);
    CHECK(!RegCloseKey(key), 15);
    key = open(MACHINE, branch);
    TEXT(key, L"item", 1, "C:\\Inchiki\\GuestApp\\job.exe");
    TEXT(key, L"Here", 2, "%APPDATA%");
    TEXT(key, L"Hash", 1, "#word");
    check(key, L"Code", 3, "\1\x7f\xfa\0", 4);
    CHECK(!RegCloseKey(key), 16);
    CHECK(RegOpenKeyExW(MACHINE, branch, 0, 0x102, &key) == 5, 31);
    CHECK(RegOpenKeyExW(MACHINE, branch, 0, 0x201, &key) == 2, 32);
    CHECK(RegOpenKeyExW(MACHINE, L"Software\\OldProbe", 0, 1, &key) == 2, 33);
    key = open(CLASSES, L"IBTest");
    TEXT(key, 0, 1, "Test class");
    TEXT(key, L"URL Protocol", 1, "");
    CHECK(!RegCloseKey(key), 17);
    key = open(MACHINE, L"Software\\Classes\\IBTest\\shell\\open\\command");
    TEXT(key, 0, 1, "\"C:\\Inchiki\\GuestApp\\job.exe\" \"%1\"");
    CHECK(!RegCloseKey(key), 18);
    key = open(CLASSES, L"IBEmpty");
    D size = 0;
    CHECK(RegQueryValueExW(key, 0, 0, 0, 0, &size) == 2 && !RegCloseKey(key), 19);
    D i = MsiGetComponentPathW(product[0], machine, 0, 0) == 3 ? 0 : 1;
    CHECK(MsiGetComponentPathW(product[i ^ 1], user, 0, 0) == -1, 20);
    const W *id = product[i];
    PATH(user, "21:\\Software\\IBProbe\\Item");
    PATH(machine, "22:\\Software\\IBProbe\\Item");
    PATH(empty, "20:\\IBEmpty\\");
    append("values=8 components=3");
    finish(0);
}
