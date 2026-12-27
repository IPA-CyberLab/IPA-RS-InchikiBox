// Request default paths without creating anything on the reference machine.
// Only cross-API relationships leave the guest, never a path or user name.
#include "api.h"
static const Folder desktop = {
    0xb4bfcc3a, 0xdb2c, 0x424c, {0xb0, 0x29, 0x7f, 0xe9, 0x9a, 0x87, 0xc6, 0x41}};
static const Folder system32 = {
    0x1ac14e77, 0x02e7, 0x4e5d, {0xb7, 0x44, 0x2e, 0xb1, 0xae, 0x51, 0x98, 0xb7}};
static const Folder windows = {
    0xf38bf404, 0x1d43, 0x42f2, {0x93, 0x05, 0x67, 0xde, 0x0b, 0x28, 0xfc, 0x23}};
static const Folder images = {
    0x33e28130, 0x4e1e, 0x4676, {0x83, 0x5a, 0x98, 0x39, 0x5c, 0x3b, 0xc3, 0xbb}};
static W text[261], converted[261];
static char narrow[261];
static void pair(const Folder *folder, U id) {
    W *path = 0, *another = 0;
    note(SHGetKnownFolderPath(folder, Default | NoVerify, 0, &path));
    CHECK(path && *path && len(path) < 260, 1);
    note(path[len(path) - 1] != '\\');
    note(SHGetKnownFolderPath(folder, Default | NoVerify, 0, &another));
    note(another && another != path && same(path, another));
    CoTaskMemFree(another);
    narrow[260] = text[260] = 0x51;
    note(SHGetFolderPathW(0, id | NoVerify, 0, 1, text));
    note(same(text, path) && text[260] == 0x51);
    note(SHGetFolderPathA(0, id | NoVerify, 0, 1, narrow));
    note(narrow[260] == 0x51 && MultiByteToWideChar(0, 0, narrow, -1, converted, 260) > 0 &&
         same(converted, path));
    CoTaskMemFree(path);
}
void start(void) {
    H shell = GetModuleHandleW(L"shell32.dll");
    CHECK(shell && GetProcAddress(shell, "SHGetKnownFolderPath"), 2);
    pair(&profile, 40);
    pair(&personal, 5);
    pair(&desktop, 16);
    pair(&roaming, 26);
    pair(&local, 28);
    pair(&windows, 36);
    pair(&system32, 37);
    pair(&images, 39);
    W *p = 0;
    note(SHGetKnownFolderPath(&profile, 0, 0, &p));
    note(SHGetSpecialFolderPathW(0, text, 40, 0) != 0);
    note(p && same(text, p));
    note(SHGetSpecialFolderPathA(0, narrow, 40, 0) != 0);
    note(p && MultiByteToWideChar(0, 0, narrow, -1, converted, 260) > 0 && same(converted, p));
    CoTaskMemFree(p);
    done();
}
