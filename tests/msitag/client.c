// Numeric UTF-16 values of a short prefix added to our own literal
// field. No user data, machine properties or installation are involved.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiSetInternalUI(D, Q *);
API int MsiProcessMessage(D, D, D);
static W absolute[512];
static const W file[] = L"InfoField.msi";
static void tag(D h, D row, D type, const char *name) {
    CHECK(!MsiRecordSetStringW(row, 0, L"x"), 20);
    D r = MsiProcessMessage(h, type, row);
    W text[32];
    D len = 32;
    CHECK(!MsiRecordGetStringW(row, 0, text, &len) && len && len <= 12 && text[len - 1] == 'x', 21);
    append(name);
    number(r);
    for (D i = 0; i + 1 < len; i++) {
        append(",");
        number(text[i]);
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
    D row = MsiCreateRecord(2);
    CHECK(row && !MsiRecordSetInteger(row, 1, 79), 13);
    tag(h, row, 0x04000000, "int=");
    tag(h, row, 0x03000004, " user=");
    CHECK(!MsiRecordSetInteger(row, 1, 0), 14);
    tag(h, row, 0x04000000, " zero=");
    CHECK(!MsiRecordSetInteger(row, 1, -2), 15);
    tag(h, row, 0x04000000, " neg=");
    CHECK(!MsiRecordSetStringW(row, 1, L"79"), 16);
    tag(h, row, 0x04000000, " num=");
    CHECK(!MsiRecordSetStringW(row, 1, L"item"), 17);
    tag(h, row, 0x04000000, " text=");
    CHECK(!MsiRecordSetStringW(row, 1, 0), 18);
    tag(h, row, 0x04000000, " empty=");
    CHECK(!MsiCloseHandle(row) && !MsiCloseHandle(h) && MsiSetInternalUI(old, 0) == 2, 22);
    CHECK(DeleteFileW(file), 23);
    CoUninitialize();
    finish(0);
}
