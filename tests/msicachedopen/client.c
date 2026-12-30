// Run in an existing, private service volume after unmounting the medium.
// No path or registration of a third-party product is requested.
typedef unsigned int D;
typedef unsigned short W;
typedef void *H;
#define API __declspec(dllimport)
#define CHECK(expr, n)                                                                             \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API H GetStdHandle(D);
API int WriteFile(H, const void *, D, D *, H);
#include "../msiabsent/open.h"
API D MsiGetActiveDatabase(D);
API D MsiDatabaseOpenViewW(D, const W *, D *);
API D MsiViewExecute(D, D);
API D MsiViewFetch(D, D *);
API D MsiRecordGetStringW(D, D, W *, D *);
API D MsiCloseAllHandles(void);
static const W codes[][39] = {L"{0C78F314-8DB1-4A5C-98F2-E347115B9614}",
                              L"{2EFA3EE4-74AD-4EB7-99B7-71E9276498BE}"};
static int same(const W *a, D length, const W *b) {
    if (length >= 64 || a[length])
        return 0;
    for (D i = 0; i < length; i++)
        if (!b[i] || a[i] != b[i])
            return 0;
    return !b[length];
}
static void property(D product, const W *key, const W *value) {
    W text[64];
    D n = 64;
    CHECK(!MsiGetProductPropertyW(product, key, text, &n) && same(text, n, value), 10);
}
static D query(D db, const W *sql) {
    D v = 0;
    CHECK(!MsiDatabaseOpenViewW(db, sql, &v) && v, 11);
    return v;
}
static void read_first(D view, const W *value) {
    D record = 0, n = 64;
    W s[64];
    CHECK(!MsiViewExecute(view, 0) && !MsiViewFetch(view, &record) && record, 12);
    CHECK(!MsiRecordGetStringW(record, 1, s, &n) && same(s, n, value), 13);
    CHECK(!MsiCloseHandle(record) && !MsiCloseHandle(view), 14);
}
void start(void) {
    D a = 0, b = 0, spare = 0, n = 0;
    CHECK(!CoInitializeEx(0, 0), 1);
    D status = MsiOpenProductW(codes[0], &a);
    CHECK(!status || status == 1605, 2);
    D arm = status == 1605;
    if (arm)
        CHECK(!MsiOpenProductW(codes[1], &a), 3);
    CHECK(a && !MsiOpenProductW(codes[arm], &b) && b && a != b, 4);
    property(a, L"ProductCode", codes[arm]);
    property(b, L"ProductName", L"InchikiBox Cached Service");
    property(b, L"Caption", L"日本");
    D db = MsiGetActiveDatabase(a);
    CHECK(db && !MsiCloseHandle(a), 5);
    D file = query(db, L"SELECT `FileName` FROM `File` WHERE `File`='First'");
    D service = query(db, L"SELECT `Name` FROM `ServiceInstall`");
    CHECK(!MsiCloseHandle(db), 6);
    read_first(service, L"IBoxTest-F64A19D5");
    CHECK(MsiOpenProductW(codes[arm], &spare) == 8 && !spare, 7);
    read_first(file, L"job.exe");
    CHECK(!MsiOpenProductW(codes[arm], &spare) && spare && spare != a, 8);
    property(b, L"ProductVersion", L"1.2.3");
    property(spare, L"ProductCode", codes[arm]);
    CHECK(MsiCloseAllHandles() == 2, 9);
    CoUninitialize();
    CHECK(WriteFile(GetStdHandle(-11), arm ? "A" : "X", 1, &n, 0) && n == 1, 15);
    ExitProcess(0);
}
