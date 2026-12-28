#include "api.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
static W absolute[512], buf[256];
static const W path[] = L"GuestFiles.msi";
static int property(D session, const W *key, const W *expected) {
    D n = 256;
    return !MsiGetPropertyW(session, key, buf, &n) && n < 256 && !buf[n] && same(buf, expected);
}
static int string_info(D info, D id, const W *s) {
    D type = 0, n = 256;
    return !MsiSummaryInfoGetPropertyW(info, id, &type, 0, 0, buf, &n) && type == 30 && n < 256 &&
           !buf[n] && same(buf, s);
}
static void summary(void) {
    D db = 0, info = 0, n = 0, type = 0;
    int value = 0;
    CHECK(!MsiOpenDatabaseW(path, 0, &db), 20);
    CHECK(!MsiGetSummaryInformationW(db, 0, 0, &info) && info, 21);
    CHECK(!MsiSummaryInfoGetPropertyCount(info, &n) && n == 9, 22);
    CHECK(string_info(info, 3, WIDE_LITERAL(PRODUCT_NAME)), 23);
    CHECK(string_info(info, 7, ARCHTEXT), 24);
    CHECK(string_info(info, 9, PACKAGE_ID), 25);
    CHECK(!MsiSummaryInfoGetPropertyW(info, 14, &type, &value, 0, 0, 0) && type == 3 &&
              value == 500,
          26);
    CHECK(!MsiSummaryInfoGetPropertyW(info, 15, &type, &value, 0, 0, 0) && type == 3 && value == 8,
          27);
    CHECK(!MsiCloseHandle(info) && !MsiCloseHandle(db), 28);
}
static void profile(D session) {
    CHECK(property(session, L"ProductName", WIDE_LITERAL(PRODUCT_NAME)), 31);
    CHECK(property(session, L"ProductCode", PRODUCT_ID), 32);
    CHECK(property(session, L"ProductVersion", L"1.2.3"), 33);
    CHECK(property(session, L"Caption", L"日本"), 34);
    CHECK(property(session, L"Mode", L"Offline"), 35);
    CHECK(MsiEvaluateConditionW(session, L"Mode=\"Offline\" AND NOT Missing") == 1, 36);
    CHECK(MsiEvaluateConditionA(session, "Mode=\"Online\" OR 0") == 0, 37);
    CHECK(MsiEvaluateConditionW(session, L"(Mode ~= \"offline\") AND 9>2") == 1, 38);
    CHECK(!MsiSetPropertyW(session, L"Mode", L"Local") && property(session, L"Mode", L"Local"), 39);
    CHECK(!MsiSetPropertyA(session, "Amount", "12") &&
              MsiEvaluateConditionA(session, "Amount >= 10") == 1,
          40);
    D row = MsiCreateRecord(1), n = 256;
    CHECK(row && !MsiRecordSetStringW(row, 0, L"[Mode] [1]"), 41);
    CHECK(!MsiRecordSetStringW(row, 1, L"file") && !MsiFormatRecordW(session, row, buf, &n), 42);
    CHECK(n == 10 && same(buf, L"Local file") && !MsiCloseHandle(row), 43);
    CHECK(!MsiSetPropertyW(session, L"Amount", 0) && property(session, L"Amount", L""), 44);
    D db = MsiGetActiveDatabase(session), view = 0;
    CHECK(db && !MsiDatabaseOpenViewW(db, L"SELECT `Value` FROM `Property` WHERE `Property`='Mode'",
                                      &view),
          45);
    CHECK(!MsiViewExecute(view, 0) && !MsiViewFetch(view, &row), 46);
    CHECK(match(row, 1, L"Offline") && !MsiCloseHandle(row), 47);
    CHECK(!MsiViewClose(view) && !MsiCloseHandle(view) && !MsiCloseHandle(db), 48);
}
static void internal(D session) {
    D peer = 0, summary = 0, n = 16, type = 0;
    char ansi[16];
    CHECK(!MsiOpenPackageExA("GuestFiles.msi", 1, &peer) && property(peer, L"Mode", L"Offline"),
          50);
    CHECK(MsiEvaluateConditionW(session, L"") == 2 && MsiEvaluateConditionW(session, L"(") == 3,
          51);
    CHECK(MsiEvaluateConditionW(session, L"NOT (1 OR 0) AND 0 OR 1 AND 1") == 1, 52);
    CHECK(MsiEvaluateConditionW(session, L"Bad =") == 3 &&
              MsiEvaluateConditionA(session, "v >< 3") == 3,
          53);
    CHECK(!MsiGetPropertyA(session, "Caption", ansi, &n) && n == 4 && (B)ansi[1] == 0xfa, 54);
    CHECK(!MsiCloseHandle(peer) && MsiGetActiveDatabase(peer) == 0, 55);
    CHECK(!MsiGetSummaryInformationA(0, "GuestFiles.msi", 0, &summary), 56);
    n = 4;
    CHECK(MsiSummaryInfoGetPropertyA(summary, 4, &type, 0, 0, ansi, &n) == 234 && type == 30 &&
              n == 10,
          57);
    CHECK(!MsiCloseHandle(summary), 58);
    for (D i = 0; i < 192; i++) {
        CHECK(!MsiSetPropertyW(session, L"Mutable", L"Temporary") &&
                  !MsiSetPropertyW(session, L"Mutable", 0),
              59);
        CHECK(property(session, L"Caption", L"日本") && property(session, L"Mode", L"Local"), 60);
    }
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 9);
    create(path, package, sizeof(package));
    summary();
    // A Windows Installer service may have a different current directory.
    // Resolve exactly the file we created before crossing that boundary.
    D length = GetFullPathNameW(path, 512, absolute, 0);
    CHECK(length && length < 512, 29);
    D session = 0, status = MsiOpenPackageExW(absolute, 1, &session);
    CHECK(!status, status);
    CHECK(session, 30);
    profile(session);
    if (private_profile())
        internal(session);
    CHECK(!MsiCloseHandle(session), 61);
    CHECK(DeleteFileW(path), 62);
    CoUninitialize();
    ExitProcess(0);
}
