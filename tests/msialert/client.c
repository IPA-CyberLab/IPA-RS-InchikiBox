// Field-zero formatting in a quiet, non-installing session for our own
// fixture. Never display a dialog or print messages from another package.
#include "../msipkg/output.h"
#include <fixture.h>
typedef int(__stdcall *Hook)(Q, D, const W *);
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiSetInternalUI(D, Q *);
API Hook MsiSetExternalUIW(Hook, D, Q);
API int MsiProcessMessage(D, D, D);
static W absolute[512];
static const W file[] = L"AlertField.msi";
static volatile D seen, calls;
static int __stdcall capture(Q arg, D type, const W *value) {
    CHECK(arg == 74 && value, 42);
    calls++;
    if (same(value, L"エラー 79。x79"))
        seen |= 1;
    if (same(value, L"警告 79。x79"))
        seen |= 2;
    if (same(value, L"x79"))
        seen |= 4;
    if (same(value, L"x0"))
        seen |= 8;
    return (type >> 24) == 2 ? 2 : 1;
}
static void alert(D h, D row, D type, const char *tag) {
    CHECK(!MsiRecordSetStringW(row, 0, L"x[1]"), 20);
    seen = calls = 0;
    D result = MsiProcessMessage(h, type, row);
    W text[64];
    D n = 64;
    CHECK(!MsiRecordGetStringW(row, 0, text, &n) && n < 64, 21);
    append(tag);
    number(result);
    append(",");
    number(calls);
    append(",");
    number(seen);
    append(",");
    number(n);
    if (n > 4 && n < 16) {
        for (D i = 0; i < n - 4; i++) {
            append(",");
            number(text[i]);
        }
    }
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 9);
    create(file, package, sizeof(package));
    D n = GetFullPathNameW(file, 512, absolute, 0);
    CHECK(n && n < 512, 10);
    D old = MsiSetInternalUI(2, 0);
    CHECK(old && MsiSetInternalUI(0, 0) == 2, 11);
    D h;
    CHECK(!MsiOpenPackageExW(absolute, 1, &h), 12);
    D row = MsiCreateRecord(1);
    CHECK(row && !MsiRecordSetInteger(row, 1, 79), 13);
    alert(h, row, 0x01000000, "quiet=");
    CHECK(!MsiSetExternalUIW(capture, 6, 74), 14);
    alert(h, row, 0x01000000, " error=");
    alert(h, row, 0x02000001, " warn=");
    alert(h, row, 0x03000004, " filtered=");
    CHECK(!MsiRecordSetInteger(row, 1, 0), 15);
    alert(h, row, 0x01000000, " zero=");
    CHECK(MsiSetExternalUIW(0, 0, 0) == capture, 16);
    CHECK(!MsiCloseHandle(row) && !MsiCloseHandle(h) && MsiSetInternalUI(old, 0) == 2, 22);
    CHECK(DeleteFileW(file), 23);
    CoUninitialize();
    finish(0);
}
