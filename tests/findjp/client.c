// Japanese session volume. U+8868 ends in 0x5c in CP932.
#include "../longfile/api.h"
#define LABEL "\x95\x5c"
#define ROOT "C:\\Inchiki\\"
#define FILE_A LABEL ".x"
static char out[260];
static void lookup(const char *list, const char *expected) {
    char *leaf = 0;
    U n = SearchPathA(list, LABEL, ".x", 260, out, &leaf);
    note(n);
    note(n && equal_a(out, expected));
    note(n && leaf == out + n - (sizeof FILE_A - 1) && equal_a(leaf, FILE_A));
}
void start(void) {
    CHECK(CreateDirectoryW(L"表", 0) && CreateDirectoryW(L"Work", 0), 21);
    create(L"表\\表.x");
    create(L"Work\\表.x");
    CHECK(SetCurrentDirectoryW(L"Work"), 22);
    CHECK(SetEnvironmentVariableW(L"pAtH", L"Z:\\none;C:\\Inchiki\\表"), 23);
    CHECK(SetEnvironmentVariableW(key, L"1"), 24);
    note(!!NeedCurrentDirectoryForExePathA(FILE_A));
    note(!!NeedCurrentDirectoryForExePathA(".\\" FILE_A));
    lookup(0, ROOT "Work\\" FILE_A);
    CHECK(SetSearchPathMode(1), 25);
    lookup(0, ROOT LABEL "\\" FILE_A);
    note(GetLongPathNameA(out, out, 260));
    note(equal_a(out, ROOT LABEL "\\" FILE_A));
    CHECK(SetSearchPathMode(0x10000), 26);
    lookup(0, ROOT "Work\\" FILE_A);
    lookup("..\\" LABEL ";.", ROOT LABEL "\\" FILE_A);
    note(SearchPathA("..\\" LABEL, FILE_A, ".y", 3, out, 0));
    CHECK(DeleteFileW(L"表.x"), 27);
    lookup(0, ROOT LABEL "\\" FILE_A);
    CHECK(SetEnvironmentVariableW(L"Path", 0), 28);
    note(SearchPathA(0, FILE_A, 0, 260, out, 0));
    note(GetLastError());
    note(SearchPathA("C:\\Other;Z:\\none", FILE_A, 0, 260, out, 0));
    note(GetLastError());
    CHECK(SetCurrentDirectoryW(L".."), 29);
    CHECK(DeleteFileW(L"表\\表.x"), 30);
    CHECK(RemoveDirectoryW(L"表") && RemoveDirectoryW(L"Work"), 31);
    finish();
}
