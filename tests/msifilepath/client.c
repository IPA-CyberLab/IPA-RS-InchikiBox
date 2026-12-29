// Read formatting results only on our embedded fresh MSI. No INSTALL,
// file open at a formatted path or custom action. Do not print host paths.
#include "../msipkg/output.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
API D GetFileAttributesW(const W *);
API D MsiDoActionW(D, const W *);
static W path[512], folder[512], text[512], want[512];
static const W file[] = L"PrivateFormat.msi";
static D h, row, offset;
static void format(const char *label, const W *pattern, const W *suffix) {
    D n = 512;
    CHECK(!MsiRecordSetStringW(row, 0, pattern), 20);
    D rc = MsiFormatRecordW(h, row, text, &n);
    append(label);
    number(rc);
    append(",");
    if (rc || n >= 512 || text[n]) {
        number(9);
        return;
    }
    D end = offset;
    for (D i = 0; suffix[i]; i++)
        want[end++] = suffix[i];
    want[end] = 0;
    number(!n ? 0 : same(text, want) ? 1 : 2);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 8);
    create(file, package, sizeof(package));
    W *base = 0;
    D len = GetFullPathNameW(file, 512, path, &base);
    CHECK(len && len < 460 && base && base > path && base < path + len, 9);
    while (path + offset < base) {
        folder[offset] = want[offset] = path[offset];
        offset++;
    }
    CHECK(!MsiOpenPackageExW(path, 1, &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", folder), 11);
    row = MsiCreateRecord(1);
    CHECK(row && !MsiRecordSetStringW(row, 1, L".ok"), 12);
    const W *one = L"GuestApp\\One.txt", *group = L"GuestApp\\";
    format("before=", L"[#First]", one);
    format(" beforedir=", L"[$Documents]", group);
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 13);
    CHECK(!MsiDoActionW(h, L"FileCost"), 14);
    format(" costing=", L"[#First]", one);
    CHECK(!MsiDoActionW(h, L"CostFinalize"), 15);
    format(" first=", L"[#First]", one);
    format(" second=", L"[#Second]", L"GuestApp\\Two.txt");
    format(" directory=", L"[$Documents]", group);
    format(" missing=", L"[#Unlisted]", one);
    format(" mixed=", L"[#First][1]", L"GuestApp\\One.txt.ok");
    D size = 3;
    append(" short=");
    number(MsiFormatRecordW(h, row, text, &size));
    append(",");
    number(size == offset + 19);
    if (private_profile()) {
        CHECK(!MsiRecordSetStringW(row, 0, L"[#../First]"), 21);
        size = 512;
        CHECK(MsiFormatRecordW(h, row, text, &size) == 50, 22);
        CHECK(!MsiRecordSetStringW(row, 0, L"[!First]"), 23);
        size = 512;
        CHECK(MsiFormatRecordW(h, row, text, &size) == 50, 24);
        CHECK(!MsiSetPropertyW(h, L"APPDIR", folder), 25);
        format(" reset=", L"[#First]", one);
        CHECK(GetFileAttributesW(L"GuestApp") == ~0ul, 26);
    }
    CHECK(!MsiCloseHandle(row) && !MsiCloseHandle(h) && DeleteFileW(file), 16);
    CoUninitialize();
    finish(0);
}
