// Private profile only. Verify our read-only cache policy on a database
// that outlives its registered product. No original package is mounted.
typedef unsigned short W;
typedef unsigned int D;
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
API D MsiEnumProductsW(D, W *);
API D MsiGetActiveDatabase(D);
API D MsiDatabaseOpenViewW(D, const W *, D *);
API D MsiDatabaseIsTablePersistentW(D, const W *);
API D MsiViewExecute(D, D);
API D MsiViewFetch(D, D *);
API D MsiCloseAllHandles(void);
void start(void) {
    W code[39];
    D product = 0, view = 0, row = 0, n = 0;
    CHECK(!CoInitializeEx(0, 2), 1);
    CHECK(!MsiEnumProductsW(0, code), 2);
    CHECK(!MsiOpenProductW(code, &product) && product, 3);
    D db = MsiGetActiveDatabase(product);
    CHECK(db && !MsiCloseHandle(product), 4);
    D table = MsiDatabaseIsTablePersistentW(db, L"Binary");
    CHECK(table == 1 || table == 2, 5);
    if (table == 1) {
        CHECK(MsiDatabaseOpenViewW(db, L"SELECT `Data` FROM `Binary`", &view) == 50 && !view, 6);
        CHECK(MsiDatabaseOpenViewW(db, L"SELECT * FROM `Binary`", &view) == 50 && !view, 7);
    }
    CHECK(MsiDatabaseOpenViewW(db, L"SELECT `Data` FROM `_Streams` WHERE `Name`=?", &view) == 50 &&
              !view,
          8);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Property` FROM `Property`", &view) && view, 9);
    CHECK(!MsiCloseHandle(db) && !MsiViewExecute(view, 0), 10);
    CHECK(!MsiViewFetch(view, &row) && row, 11);
    CHECK(MsiCloseAllHandles() == 2, 12);
    CoUninitialize();
    CHECK(WriteFile(GetStdHandle(-11), table == 1 ? "B" : "R", 1, &n, 0) && n == 1, 13);
    ExitProcess(0);
}
