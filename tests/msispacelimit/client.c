// Private ephemeral volume only. Vary the remaining bytes without
// changing the package. Never run an installation or service action.
typedef unsigned long D;
typedef unsigned short W;
typedef unsigned long long Q;
#define API __declspec(dllimport)
API Q CreateFileW(const W *, D, D, void *, D, D, Q);
API int CloseHandle(Q);
API int DeleteFileW(const W *);
API D GetFileAttributesW(const W *);
API int SetFilePointerEx(Q, Q, Q *, D);
API int SetEndOfFile(Q);
API int GetDiskFreeSpaceExW(const W *, Q *, Q *, Q *);
API int WriteFile(Q, const void *, D, D *, void *);
API __declspec(noreturn) void ExitProcess(D);
API D CoInitializeEx(void *, D);
API void CoUninitialize(void);
API D MsiOpenPackageW(const W *, D *);
API D MsiCloseHandle(D);
API D MsiDoActionW(D, const W *);
API D MsiGetPropertyW(D, const W *, W *, D *);
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiGetFeatureCostW(D, const W *, D, int, int *);
API D MsiSetInstallLevel(D, int);
API D MsiSetComponentStateA(D, const char *, int);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#include "../msipkg/report.h"
static D h;
static Q file, initial;
static const W pad[] = L"CostTest.tmp";
static Q available(void) {
    Q free = 0, capacity;
    CHECK(GetDiskFreeSpaceExW(0, &free, &capacity, 0), 1);
    CHECK(free <= capacity && capacity >= 65536 && capacity <= 1024 * 1024, 2);
    return free;
}
static void leave(D remain) {
    CHECK(remain <= initial && SetFilePointerEx(file, initial - remain, 0, 0), 3);
    CHECK(SetEndOfFile(file) && available() == remain, 4);
}
static void cost(int level, int exclude) {
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 5);
    CHECK(!MsiDoActionW(h, L"FileCost"), 6);
    CHECK(!MsiDoActionW(h, L"CostFinalize"), 7);
    CHECK(!MsiSetInstallLevel(h, level), 8);
    if (exclude)
        CHECK(!MsiSetComponentStateA(h, "Addendum", 2), 9);
}
static void validate(D remain, int enough) {
    leave(remain);
    D code = MsiDoActionW(h, L"InstallValidate");
    CHECK(code == (enough ? 0 : 1603), 10);
    W flag[8];
    D n = 8;
    CHECK(!MsiGetPropertyW(h, L"CostingComplete", flag, &n) && n == 1 && flag[0] == '1', 11);
    n = 8;
    CHECK(!MsiGetPropertyW(h, L"OutOfDiskSpace", flag, &n), 12);
    CHECK(enough ? !n : n == 1 && flag[0] == '1', 13);
    CHECK(available() == remain && GetFileAttributesW(L"GuestApp") == ~0ul, 14);
    CHECK(MsiSetComponentStateA(h, "Addendum", 3) == 50, 15);
    if (pos)
        append("/");
    number(code);
}
static void amount(const W *name, int tree) {
    int units = 0;
    CHECK(!MsiGetFeatureCostW(h, name, tree, 3, &units) && units >= 0, 16);
    append(",");
    number(units);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 25);
    CHECK(!MsiOpenPackageW(L"D:\\Package.msi", &h), 17);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki"), 18);
    CHECK(!MsiSetPropertyW(h, L"EXTRAS", L"off"), 19);
    initial = available();
    CHECK(initial >= 8192, 20);
    file = CreateFileW(pad, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(file != ~0ull, 21);
    cost(1, 0);
    validate(4095, 0);
    validate(4096, 1);
    amount(L"Main", 0);
    amount(L"Main", 1);
    amount(L"Extras", 0);
    amount(L"Extras", 2);
    cost(2, 0);
    validate(8191, 0);
    validate(8192, 1);
    amount(L"Main", 1);
    cost(2, 1);
    validate(4096, 1);
    CHECK(!MsiSetPropertyW(h, L"OMITDOC", L"1"), 22);
    cost(2, 0);
    validate(4096, 1);
    amount(L"Main", 1);
    CHECK(CloseHandle(file) && DeleteFileW(pad) && available() == initial, 23);
    CHECK(!MsiCloseHandle(h), 24);
    CoUninitialize();
    finish(0);
}
