// Record the changes made to field zero of our own fixed records.
// Log only test tokens and printable ASCII punctuation. No user input.
#include "../msipkg/output.h"
#include <fixture.h>
typedef int(__stdcall *Hook)(Q, D, const W *);
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiSetInternalUI(D, Q *);
API Hook MsiSetExternalUIW(Hook, D, Q);
API int MsiProcessMessage(D, D, D);
static const W file[] = L"RecordShape.msi";
static W absolute[512], captured[48];
static int __stdcall on_message(Q arg, D type, const W *s) {
    if (!s || arg != 5 || ((type >> 24) != 3 && (type >> 24) != 4))
        return -1;
    for (D i = 0; i < 47 && (captured[i] = s[i]); i++) {
    }
    return 1;
}
static void describe(const W *s) {
    append("/");
    for (D i = 0; i < 47 && s[i]; i++) {
        D c = s[i];
        if (c == 'x' || (c >= '0' && c <= '9') || c == '[' || c == ']') {
            CHECK(pos < sizeof(out), 31);
            out[pos++] = c;
        } else if (c == ' ') {
            append("_");
        } else if ((c >= 33 && c <= 47) || (c >= 58 && c <= 64) || (c >= 91 && c <= 96) ||
                   (c >= 123 && c <= 126) || c == 9 || c == 10 || c == 13) {
            append(".");
            number(c);
            append(".");
        } else
            append("?");
    }
}
static void inspect(D h, D row, D type, const char *label) {
    captured[0] = 0;
    D result = MsiProcessMessage(h, type, row);
    W format[64], rendered[64];
    D size = 64;
    CHECK(!MsiRecordGetStringW(row, 0, format, &size) && size < 64, 33);
    size = 64;
    CHECK(!MsiFormatRecordW(h, row, rendered, &size) && size < 64, 34);
    append(label);
    number(result);
    describe(format);
    describe(rendered);
    describe(captured);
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
    CHECK(row && !MsiRecordSetStringW(row, 0, L"x [1]") && !MsiRecordSetInteger(row, 1, 79), 13);
    inspect(h, row, 0x04000000, "quiet=");
    CHECK(!MsiSetExternalUIW(on_message, 24, 5), 14);
    CHECK(!MsiRecordSetStringW(row, 0, L"x [1]"), 15);
    inspect(h, row, 0x04000000, " info=");
    CHECK(!MsiRecordSetInteger(row, 1, 81), 16);
    inspect(h, row, 0x04000000, " again=");
    CHECK(!MsiRecordSetStringW(row, 0, L"x [1]"), 17);
    inspect(h, row, 0x03000004, " user=");
    CHECK(!MsiRecordSetStringW(row, 0, L"[2]") && !MsiRecordSetInteger(row, 2, 42), 18);
    inspect(h, row, 0x04000000, " two=");
    CHECK(!MsiRecordSetStringW(row, 0, L"x"), 19);
    inspect(h, row, 0x04000000, " plain=");
    CHECK(MsiSetExternalUIW(0, 0, 0) == on_message, 20);
    CHECK(!MsiCloseHandle(row) && !MsiCloseHandle(h) && MsiSetInternalUI(old, 0) == 2, 21);
    CHECK(DeleteFileW(file), 22);
    CoUninitialize();
    finish(0);
}
