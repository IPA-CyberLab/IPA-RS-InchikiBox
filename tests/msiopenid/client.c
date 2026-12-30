// Runs only on our own session-private volumes, after the installing
// process has exited. The original installation medium is never mounted.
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
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiDoActionW(D, const W *);
API D MsiGetActiveDatabase(D);
API int MsiGetDatabaseState(D);
API D MsiDatabaseOpenViewW(D, const W *, D *);
API D MsiViewExecute(D, D);
API D MsiViewFetch(D, D *);
API D MsiRecordGetStringA(D, D, char *, D *);
API D MsiCloseAllHandles(void);
static const W products[][39] = {L"{B14D613C-6988-47D0-A049-5032302966CF}",
                                 L"{3B3EB349-A61A-442D-9880-6D120F3621ED}"};
static int same(const W *a, const W *b) {
    for (D i = 0; i < 40; i++) {
        if (a[i] != b[i])
            return 0;
        if (!b[i])
            return 1;
    }
    return 0;
}
static void check_value(D h, const W *name, const W *text, D step) {
    W value[41];
    D needed = 0, n = 40;
    CHECK(!MsiGetProductPropertyW(h, name, 0, &needed) && needed < 40, step);
    value[0] = value[40] = '#';
    CHECK(!MsiGetProductPropertyW(h, name, value, &n) && needed == n && same(value, text) &&
              value[40] == '#',
          step);
}
static void complete(char status) {
    D written = 0;
    CHECK(!MsiCloseAllHandles(), 70);
    CoUninitialize();
    CHECK(WriteFile(GetStdHandle(-11), &status, 1, &written, 0) && written == 1, 71);
    ExitProcess(0);
}
void start(void) {
    W code[39], text[8];
    char key[39], value[16];
    D h = 0, k = 0, db = 0, view = 0, row = 0, spare = 0;
    CHECK(MsiOpenProductW(products[0], &h) == 1603 && !h, 1);
    CHECK(!CoInitializeEx(0, 0), 2);
    if (MsiEnumProductsW(0, code) == 259) {
        CHECK(MsiOpenProductW(products[0], &h) == 1605 && !h, 3);
        CHECK(MsiOpenProductW(products[1], &h) == 1605 && !h, 4);
        complete('-');
    }
    D arch = same(code, products[1]);
    CHECK(same(code, products[arch]), 5);
    CHECK(MsiOpenProductW(products[!arch], &h) == 1605 && !h, 6);
    CHECK(MsiOpenProductW(code, 0) == 87, 7);
    for (D i = 0; i < 39; i++)
        key[i] = (char)(code[i] >= 'A' && code[i] <= 'F' ? code[i] + 32 : code[i]);
    CHECK(!MsiOpenProductA(key, &h) && h, 8);
    CHECK(!MsiOpenProductW(code, &k) && k && k != h, 9);
    CHECK(MsiOpenProductW(code, &spare) == 8 && !spare, 10);
    check_value(h, L"ProductCode", code, 11);
    check_value(k, L"ProductName", L"InchikiBox Machine Product", 12);
    check_value(k, L"Manufacturer", L"InchikiBox", 13);
    check_value(h, L"ProductLanguage", L"1041", 14);
    check_value(h, L"productname", L"", 15);
    check_value(k, L"Unknown", L"", 16);
    D n = 3;
    text[3] = '#';
    CHECK(MsiGetProductPropertyW(h, L"Manufacturer", text, &n) == 234 && n == 10 &&
              same(text, L"In") && text[3] == '#',
          17);
    n = 4;
    value[4] = '!';
    CHECK(MsiGetProductPropertyA(k, "ProductVersion", value, &n) == 234 && n == 5 &&
              value[0] == '1' && value[1] == '.' && value[2] == '2' && !value[3] && value[4] == '!',
          18);
    n = 0;
    CHECK(!MsiGetProductPropertyA(h, "ProductCode", 0, &n) && n == 38, 19);
    CHECK(!MsiGetProductPropertyW(k, L"ProductCode", 0, 0), 20);
    CHECK(MsiGetProductPropertyA(k, "ProductCode", value, 0) == 87, 21);
    CHECK(MsiSetPropertyW(h, L"ProductName", L"Changed") == 6, 22);
    CHECK(MsiDoActionW(h, L"CostInitialize") == 6, 23);
    check_value(h, L"ProductName", L"InchikiBox Machine Product", 24);
    db = MsiGetActiveDatabase(h);
    CHECK(db && MsiGetDatabaseState(db) == 0 && MsiGetDatabaseState(h) == -1, 25);
    CHECK(MsiGetProductPropertyA(db, "ProductName", 0, &n) == 6, 26);
    CHECK(!MsiCloseHandle(h) && MsiCloseHandle(h) == 6, 27);
    CHECK(MsiGetProductPropertyW(h, L"ProductName", 0, &n) == 6, 28);
    CHECK(!MsiDatabaseOpenViewW(
              db, L"SELECT `Value` FROM `Property` WHERE `Property`='ProductVersion'", &view),
          29);
    CHECK(!MsiCloseHandle(db) && !MsiViewExecute(view, 0) && !MsiViewFetch(view, &row), 30);
    CHECK(MsiOpenProductW(code, &spare) == 8 && !spare, 31);
    CHECK(!MsiCloseHandle(view), 32);
    n = sizeof value;
    CHECK(!MsiRecordGetStringA(row, 1, value, &n) && n == 5 && value[0] == '1' && value[1] == '.' &&
              value[2] == '2' && value[3] == '.' && value[4] == '3' && !value[5],
          33);
    CHECK(!MsiCloseHandle(row), 34);
    CHECK(!MsiOpenProductW(code, &spare) && spare && spare != h, 35);
    CHECK(MsiCloseAllHandles() == 2, 36);
    CHECK(MsiGetProductPropertyW(spare, L"ProductCode", 0, &n) == 6, 37);
    complete(arch ? 'A' : 'X');
}
