// Inspect the saved, per-machine listing from another guest process.
// No maintenance command is executed.
#include "../msipkg/output.h"
#define MACHINE 0xffffffff80000002ull
API D RegOpenKeyExW(Q, const W *, D, D, Q *);
API D RegQueryValueExW(Q, const W *, D *, D *, void *, D *);
API D RegGetValueW(Q, const W *, const W *, D, D *, void *, D *);
API D RegCloseKey(Q);
API D RegEnumKeyW(Q, D, W *, D);
API D RegQueryInfoKeyW(Q, W *, D *, D *, D *, D *, D *, D *, D *, D *, D *, Q *);
static const W branch[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
static const W x64[] = L"{B14D613C-6988-47D0-A049-5032302966CF}";
static const W arm[] = L"{3B3EB349-A61A-442D-9880-6D120F3621ED}";
static D add(W *s, const W *p) {
    D n = 0;
    while (*p)
        s[n++] = *p++;
    s[n] = 0;
    return n;
}
static W data[160];
static D read_value(Q key, const W *name, D type) {
    D actual = 0, bytes = sizeof(data);
    CHECK(!RegQueryValueExW(key, name, 0, &actual, data, &bytes), 19);
    CHECK(actual == type && bytes >= 2 && bytes <= sizeof(data) && !(bytes & 1), 20);
    CHECK((type == 4 && bytes == 4) || (type == 1 && !data[bytes / 2 - 1]), 21);
    return bytes;
}
static D dword(Q key, const W *name) {
    read_value(key, name, 4);
    return data[0] | ((D)data[1] << 16);
}
static void check_string(Q key, const W *name, const W *want) {
    D length = 0;
    while (want[length])
        length++;
    CHECK(read_value(key, name, 1) == (length + 1) * 2 && same(data, want), 22);
}
void start(void) {
    Q list = 0, key = 0, second = 0, stamp = 0;
    D status = RegOpenKeyExW(MACHINE, branch, 0, 0x109, &list);
    if (status == 2) {
        append("listed=0");
        finish(0);
    }
    CHECK(!status && list, 10);
    D children = 0, max_child = 0, values = 0;
    CHECK(!RegQueryInfoKeyW(list, 0, 0, 0, &children, &max_child, 0, &values, 0, 0, 0, &stamp), 11);
    CHECK(children == 1 && max_child == 38 && !values && stamp, 12);
    W child[40], path[112], command[80];
    CHECK(!RegEnumKeyW(list, 0, child, 40) && (same(child, x64) || same(child, arm)), 13);
    CHECK(RegEnumKeyW(list, 1, data, 160) == 259, 14);
    D n = add(path, branch);
    path[n++] = '\\';
    add(path + n, child);
    CHECK(RegOpenKeyExW(MACHINE, path, 0, 0x102, &key) == 5, 15);
    CHECK(RegOpenKeyExW(MACHINE, path, 0, 0x201, &key) == 2, 16);
    CHECK(!RegOpenKeyExW(list, child, 0, 1, &key), 17);
    CHECK(!RegOpenKeyExW(MACHINE, path, 0, 0x101, &second), 18);
    CHECK(!RegCloseKey(list), 23);
    check_string(key, L"displayname", L"InchikiBox Machine Product");
    check_string(key, L"DisplayVersion", L"1.2.3");
    check_string(second, L"Publisher", L"InchikiBox");
    check_string(second, L"DisplayIcon", L"C:\\Inchiki\\Installer\\Badge.ico");
    add(command + add(command, L"MsiExec.exe /X"), child);
    check_string(key, L"UninstallString", command);
    CHECK(dword(key, L"WindowsInstaller") == 1 && dword(second, L"NoModify") == 1, 24);
    CHECK(dword(key, L"Language") == 1041 && dword(key, L"Version") == 0x01020003 &&
              dword(key, L"VersionMajor") == 1 && dword(key, L"VersionMinor") == 2, 25);
    CHECK(dword(second, L"EstimatedSize") && read_value(key, L"InstallDate", 1) == 18, 26);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(data[i] >= '0' && data[i] <= '9', 27);
    D type = 0, bytes = 0;
    CHECK(RegQueryValueExW(key, L"ModifyPath", 0, &type, 0, &bytes) == 2, 28);
    CHECK(RegQueryValueExW(key, L"NoRemove", 0, &type, 0, &bytes) == 2, 29);
    bytes = sizeof(data);
    CHECK(!RegGetValueW(MACHINE, path, L"Publisher", 2, &type, data, &bytes) &&
              type == 1 && same(data, L"InchikiBox"), 30);
    CHECK(!RegCloseKey(key) && !RegCloseKey(second), 31);
    append("listed=1 id=");
    append(same(child, x64) ? "x64" : "arm64");
    append(" version=1.2.3 icon=1 modify=0 remove=1 write=5");
    finish(0);
}
