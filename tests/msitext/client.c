// Only our two synthetic fields are displayed by this test. Unknown text
// becomes a placeholder, so localized diagnostics are never copied out.
#include "../msipkg/output.h"
#include <fixture.h>
typedef int(__stdcall *Hook)(Q, D, const W *);
API D GetFullPathNameW(const W *, D, W *, W **);
API D MsiSetInternalUI(D, Q *);
API Hook MsiSetExternalUIW(Hook, D, Q);
API int MsiProcessMessage(D, D, D);
static W absolute[512];
static const W file[] = L"EventText.msi";
static W observed[65];
static volatile D seen, filter;
static int __stdcall capture(Q arg, D type, const W *value) {
    if (arg != 0x1020304050607080ull || type != filter || !value)
        return -1;
    seen++;
    for (D i = 0; i < 64; i++) {
        observed[i] = value[i];
        if (!value[i])
            break;
    }
    return 1;
}
static void shape(const W *s) {
    for (D i = 0; s[i] && i < 64; i++) {
        W v = s[i];
        char c = v == ' ' ? '_' : v == '\n' ? 'N' : v == '\r' ? 'R' : v == '\t' ? 'T' : '?';
        const char *allowed = "item[]0123456789#.-";
        for (D j = 0; allowed[j]; j++)
            if (allowed[j] == v)
                c = (char)v;
        CHECK(pos < sizeof(out), 71);
        out[pos++] = c;
    }
}
static void sample(D session, D row, D type, const char *label) {
    W formatted[65];
    D n = 65;
    CHECK(!MsiFormatRecordW(session, row, formatted, &n) && n < 65, 32);
    filter = type;
    seen = 0;
    observed[0] = 0;
    D result = MsiProcessMessage(session, type, row);
    append(label);
    number(result);
    append("/");
    number(seen);
    append("/");
    shape(formatted);
    append("/");
    shape(observed);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 9);
    create(file, package, sizeof(package));
    D n = GetFullPathNameW(file, 512, absolute, 0);
    CHECK(n && n < 512, 20);
    D old = MsiSetInternalUI(2, 0);
    CHECK(old && MsiSetInternalUI(0, 0) == 2, 21);
    D session;
    CHECK(!MsiOpenPackageExW(absolute, 1, &session), 22);
    D row = MsiCreateRecord(1);
    CHECK(row && !MsiRecordSetStringW(row, 0, L"item [1]") && !MsiRecordSetInteger(row, 1, 79), 23);
    CHECK(!MsiSetExternalUIW(capture, 24, 0x1020304050607080ull), 24);
    sample(session, row, 0x04000000, "info=");
    CHECK(!MsiRecordSetInteger(row, 1, 81), 25);
    sample(session, row, 0x03000004, " user=");
    CHECK(!MsiRecordSetStringW(row, 1, L"item"), 26);
    sample(session, row, 0x04000000, " text=");
    CHECK(!MsiRecordSetStringW(row, 0, L"item"), 27);
    sample(session, row, 0x04000000, " plain=");
    CHECK(MsiSetExternalUIW(0, 0, 0) == capture, 28);
    CHECK(!MsiCloseHandle(row) && !MsiCloseHandle(session) && MsiSetInternalUI(old, 0) == 2, 29);
    CHECK(DeleteFileW(file), 30);
    CoUninitialize();
    finish(0);
}
