#include "api.h"
static W text[256];
static char narrow[256];
static void private_checks(D h) {
    D n = 4;
    narrow[3] = 0x7e;
    CHECK(MsiRecordGetStringA(h, 2, narrow, &n) == 234 && n == 4, 40);
    CHECK((B)narrow[0] == 0x93 && (B)narrow[1] == 0xfa && !narrow[2] && narrow[3] == 0x7e, 41);
    CHECK(!MsiRecordSetStringA(h, 3, "\x93\xfa\x96\x7b"), 42);
    n = 256;
    CHECK(!MsiRecordGetStringW(h, 3, text, &n) && n == 2 && same(text, L"日本"), 43);
    CHECK(!MsiRecordSetStringW(h, 1, L"2147483648") && MsiRecordGetInteger(h, 1) == NONE, 44);
    CHECK(!MsiRecordSetStringW(h, 1, L"-2147483647") && MsiRecordGetInteger(h, 1) == -2147483647,
          45);
    CHECK(!MsiRecordSetStringW(h, 1, L"19z") && MsiRecordGetInteger(h, 1) == NONE, 46);
    CHECK(MsiRecordSetStringA(h, 1, "\x81") == 1113 && MsiRecordDataSize(h, 1) == 3, 47);
    CHECK(!MsiCreateRecord(65536), 48);
    D sparse = MsiCreateRecord(65535);
    CHECK(sparse && !MsiRecordSetInteger(sparse, 65535, 111), 49);
    for (D i = 0; i < 300; i++) {
        D t = MsiCreateRecord(3);
        CHECK(t && !MsiRecordSetStringW(t, 1, L"abcde"), 50);
        CHECK(!MsiRecordSetStringW(t, 2, L"変更"), 51);
        CHECK(!MsiRecordSetStringW(t, 1, L"abc"), 52);
        n = 256;
        CHECK(!MsiRecordGetStringW(t, 2, text, &n) && n == 2 && same(text, L"変更"), 53);
        CHECK(!MsiCloseHandle(t) && MsiCloseHandle(t) == 6, 54);
    }
    CHECK(MsiRecordGetInteger(sparse, 65535) == 111, 55);
    CHECK(!MsiCloseHandle(sparse), 56);
}
void start(void) {
    D h = MsiCreateRecord(3);
    CHECK(h && MsiRecordGetFieldCount(h) == 3, 1);
    CHECK(MsiRecordIsNull(h, 1) && MsiRecordGetInteger(h, 1) == NONE, 2);
    CHECK(MsiRecordSetInteger(h, 4, 1) == 87, 3);
    CHECK(!MsiRecordSetInteger(h, 1, -2307), 4);
    CHECK(MsiRecordDataSize(h, 1) == 4 && MsiRecordGetInteger(h, 1) == -2307, 5);
    D n = 256;
    CHECK(!MsiRecordGetStringW(h, 1, text, &n) && n == 5 && same(text, L"-2307"), 6);
    CHECK(!MsiRecordSetStringW(h, 2, L"日本") && MsiRecordDataSize(h, 2) == 2, 7);
    n = 1;
    CHECK(MsiRecordGetStringW(h, 2, text, &n) == 234 && n == 2, 8);
    n = 3;
    CHECK(!MsiRecordGetStringW(h, 2, text, &n) && n == 2 && same(text, L"日本"), 9);
    CHECK(!MsiRecordSetStringA(h, 3, "315") && MsiRecordGetInteger(h, 3) == 315, 10);
    CHECK(!MsiRecordSetStringW(h, 0, L"[2] / [3] / [1]"), 11);
    n = 256;
    CHECK(!MsiFormatRecordW(0, h, text, &n) && same(text, L"日本 / 315 / -2307"), 12);
    CHECK(!MsiRecordSetStringA(h, 0, "[1]-[3]"), 13);
    n = 256;
    CHECK(!MsiFormatRecordA(0, h, narrow, &n) && n == 9 && narrow[5] == '-' && narrow[8] == '5',
          14);
    CHECK(!MsiRecordSetStringW(h, 3, L"") && MsiRecordIsNull(h, 3), 15);
    CHECK(!MsiRecordSetInteger(h, 1, NONE) && MsiRecordIsNull(h, 1), 16);
    if (private_profile())
        private_checks(h);
    CHECK(!MsiCloseHandle(h), 17);
    D other = MsiCreateRecord(0);
    CHECK(other && !MsiRecordGetFieldCount(other) && !MsiCloseHandle(other), 18);
    CHECK(!MsiCloseAllHandles(), 19);
    ExitProcess(0);
}
