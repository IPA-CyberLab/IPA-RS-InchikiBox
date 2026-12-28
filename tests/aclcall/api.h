#include "../services/winsvc.h"
enum { Phases = 3 };
API H CreateFileW(const W *, D, D, H, D, D, H);
API int ReadFile(H, void *, D, D *, H);
API int DeleteFileW(const W *);
API int MoveFileExW(const W *, const W *, D);
API int CopyFileW(const W *, const W *, D);
API D GetNamedSecurityInfoW(const W *, D, D, H *, H *, H *, H *, H *);
API D SetNamedSecurityInfoW(const W *, D, D, H, H, H, H);
API H LocalFree(H);
API W *GetCommandLineW(void);
#define FILEA L"acl-guest-one"
#define FILEB L"acl-guest-two"
#define FILEC L"acl-guest-three"
#define FILED L"acl-guest-four"
static D empty[2] = {0x80002, 0};
static void change_acl(const W *path, H acl) {
    CHECK(!SetNamedSecurityInfoW(path, 1, 4, 0, 0, acl, 0), 35);
}
static void inspect(const W *path, int closed) {
    H block = 0, acl = empty;
    CHECK(!GetNamedSecurityInfoW(path, 1, 4, 0, 0, &acl, 0, &block) && block, 36);
    CHECK(closed ? (acl && ((D *)acl)[0] == empty[0] && !((D *)acl)[1]) : !acl, 37);
    CHECK(!LocalFree(block), 38);
    H f = CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0);
    if (closed) {
        CHECK(f == (H)-1 && GetLastError() == 5, 39);
        CHECK(!DeleteFileW(path) && GetLastError() == 5, 40);
    } else {
        D n = 0;
        char b = 0;
        CHECK(f != (H)-1 && ReadFile(f, &b, 1, &n, 0) && n == 1 && b == 'Q' && CloseHandle(f), 41);
    }
}
