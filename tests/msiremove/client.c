// Private-volume test only. The only products this program can configure
// are our own maintenance fixtures and the fresh-only negative controls.
#include "../pathslots/output.h"
API const W *GetCommandLineW(void);
API Q CreateFileW(const W *, D, D, Q, D, D, Q);
API int CreateDirectoryW(const W *, Q);
API int CloseHandle(Q);
API D GetFileAttributesW(const W *);
API D MsiSetInternalUI(D, Q);
API D MsiEnumProductsW(D, W *);
API D MsiEnumProductsA(D, char *);
API int MsiQueryProductStateW(const W *);
API D MsiConfigureProductW(const W *, int, int);
API D MsiConfigureProductA(const char *, int, int);
API D MsiConfigureProductExW(const W *, int, int, const W *);
API D MsiConfigureProductExA(const char *, int, int, const char *);
#ifdef REMOVE_NOTES
static const W ids[][39] = {L"{31A3CA39-ACEF-4DD9-B18C-243CD62E5367}",
                            L"{2DAB3ECF-577D-4963-8131-AFEDA801AB8A}"};
static const W exe[] = L"GuestApp\\メモ帳.exe";
static const W menu[] = L"Programs\\メモ帳.lnk";
static const W document[] = L"GuestApp\\机のメモ.txt";
static const W icon[] = L"Installer\\Badge.exe";
#else
static const W ids[][39] = {
    L"{2960DD64-A93B-40DE-A48C-4EE9FEA0EB99}", L"{D07CF37C-5207-48ED-85B6-4221037620C2}",
    L"{CAE04858-FC2B-4B27-B07B-E9BBD5507868}", L"{65F9A6B3-FBA7-4AE4-AAB5-2A0C243EE080}"};
static const W exe[] = L"GuestApp\\表 ソ.exe";
static const W menu[] = L"Programs\\Launch utility.lnk";
static const W document[] = L"GuestApp\\予定.txt";
#endif
static const W cache[] = L"Installer\\Local.msi";
static const W startup[] = L"StartUp\\Startup.lnk";
static W key[39];
static char ansi[39];
static int owned(void) {
    for (D i = 0; i < sizeof ids / sizeof ids[0]; ++i) {
        D j = 0;
        while (j < 39 && key[j] == ids[i][j] && key[j] == (unsigned char)ansi[j])
            ++j;
        if (j == 39)
            return 1;
    }
    return 0;
}
static int file(const W *path) {
    Q f = CreateFileW(path, 0x80000000u, 7, 0, 3, 0, 0);
    if (f == ~(Q)0)
        return 0;
    CHECK(CloseHandle(f), 10);
    return 1;
}
static void present(int expected) {
#ifdef REMOVE_NOTES
    CHECK(file(icon) == expected, 30);
#endif
    CHECK(file(exe) == expected && file(cache) == expected, 11);
    CHECK(file(menu) == expected && file(startup) == expected, 12);
}
void start(void) {
    const W *arg = GetCommandLineW();
    D n = 0;
    while (arg[n])
        ++n;
    CHECK(n > 2 && arg[n - 2] == ' ', 13);
    W op = arg[n - 1];
    if (op == 'P') {
        CHECK(CreateDirectoryW(L"StartUp", 0), 14);
        finish(0);
    }
    if (op == 'D' || op == 'E' || op == 'K') {
        CHECK(MsiEnumProductsW(0, key) == 259 && MsiEnumProductsA(0, ansi) == 259, 15);
        present(0);
        CHECK(file(document) == (op == 'D'), 16);
        CHECK(GetFileAttributesW(L"Programs") == 0xffffffff &&
                  GetFileAttributesW(L"Installer") == 0xffffffff,
              17);
        CHECK(GetFileAttributesW(L"GuestApp") == (op == 'D' ? 16u : 0xffffffffu), 18);
        CHECK(GetFileAttributesW(L"StartUp") == (op == 'K' ? 16u : 0xffffffffu), 19);
        finish(0);
    }
    CHECK(MsiSetInternalUI(2, 0) != 0, 20);
    if (op == 'N') {
        CHECK(MsiEnumProductsW(0, key) == 259, 21);
        number(MsiConfigureProductW(ids[0], 0, 2));
        finish(0);
    }
    CHECK(!MsiEnumProductsW(0, key) && !MsiEnumProductsA(0, ansi) && owned(), 22);
    CHECK(MsiQueryProductStateW(key) == 5, 23);
    present(1);
    D status;
    Q held = 0;
    switch (op) {
    case 'W':
        status = MsiConfigureProductW(key, 0, 2);
        break;
    case 'A':
        status = MsiConfigureProductA(ansi, 1, 2);
        break;
    case 'X':
        status = MsiConfigureProductExW(key, 0, 2, L"REMOVE=ALL");
        break;
    case 'Y':
        status = MsiConfigureProductExA(ansi, 0, 2, "");
        break;
#ifdef REMOVE_NOTES
    case 'H':
        held = CreateFileW(icon, 0x80000000u, 7, 0, 3, 0, 0);
        CHECK(held != ~(Q)0, 31);
        status = MsiConfigureProductW(key, 0, 2);
        break;
#endif
    case 'B':
    case 'C':
        held = CreateFileW(op == 'B' ? exe : cache, 0x80000000u, 7, 0, 3, 0, 0);
        CHECK(held != ~(Q)0, 24);
        status = MsiConfigureProductW(key, 0, 2);
        break;
    case 'R':
        status = MsiConfigureProductExA(ansi, 0, 2, "REMOVE=Main");
        break;
    case 'U':
        status = MsiConfigureProductW(key, 0, 3);
        break;
    case 'I':
        status = MsiConfigureProductW(L"invalid", 0, 2);
        break;
    case 'M':
        status = MsiConfigureProductW(key[1] == ids[0][1] ? ids[1] : ids[0], 0, 2);
        break;
    default:
        ExitProcess(25);
    }
    if (held)
        CHECK(CloseHandle(held), 26);
    number(status);
    CHECK(MsiQueryProductStateW(key) == (status ? 5 : -1), 27);
    present(!!status);
    if (!status) {
        CHECK(MsiConfigureProductW(key, 0, 2) == 1605, 28);
        CHECK(MsiEnumProductsW(0, key) == 259 && MsiEnumProductsA(0, ansi) == 259, 29);
    }
    finish(0);
}
