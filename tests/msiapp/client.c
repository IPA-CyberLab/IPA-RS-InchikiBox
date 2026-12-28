// In normal mode inspect just the two version properties. The separate
// private fixture populates its own HKCU and never targets HKLM writes.
#include "../msipkg/output.h"
API D MsiDoActionW(D, const W *);
API D MsiDoActionA(D, const char *);
API D RegCreateKeyExW(Q, const W *, D, void *, D, D, void *, Q *, D *);
API D RegSetValueExW(Q, const W *, D, D, const void *, D);
API D RegCloseKey(Q);
API int CreateDirectoryW(const W *, void *);
API int RemoveDirectoryW(const W *);
static int property(D h, const W *name, const W *expected) {
    W value[128];
    D n = 128;
    return !MsiGetPropertyW(h, name, value, &n) && n < 128 && same(value, expected);
}
static void report(D h, const W *key) {
    W value[48];
    D n = 48;
    CHECK(!MsiGetPropertyW(h, key, value, &n) && n < 48, 21);
    for (D i = 0; i < n; i++) {
        CHECK(value[i] >= 32 && value[i] <= 126 && pos < sizeof(out), 22);
        out[pos++] = value[i];
    }
}
static const W folder[] = L"C:\\Inchiki\\Old Product";
static Q fixture(D h) {
    Q key = 0;
    CHECK(!RegCreateKeyExW(0xffffffff80000001ull, L"Software\\InchikiBox-Locator", 0, 0, 0, 0xf003f,
                           0, &key, 0),
          30);
    const W label[] = L"#試験";
    const W path[] = L"%TEMP%\\bin";
    D number = 0xfffffffe;
    B bytes[] = {0, 0xad, 0xf0};
    CHECK(!RegSetValueExW(key, L"Label", 0, 1, label, sizeof(label)), 31);
    CHECK(!RegSetValueExW(key, L"Number", 0, 4, &number, sizeof(number)), 32);
    CHECK(!RegSetValueExW(key, L"Path", 0, 2, path, sizeof(path)), 33);
    CHECK(!RegSetValueExW(key, L"Raw", 0, 3, bytes, sizeof(bytes)), 34);
    CHECK(!RegSetValueExW(key, 0, 0, 1, folder, sizeof(folder)), 35);
    CHECK(CreateDirectoryW(folder, 0), 36);
    CHECK(!MsiSetPropertyW(h, L"SELECTED", L"Number"), 37);
    CHECK(!MsiSetPropertyW(h, L"MISSING", L"keep"), 38);
    CHECK(!MsiSetPropertyW(h, L"MAJOR", L"replace"), 39);
    return key;
}
static void verify(D h, Q key) {
    CHECK(property(h, L"MAJOR", L"#10"), 40);
    CHECK(property(h, L"BUILDID", L"26300"), 41);
    CHECK(property(h, L"TITLE", L"##試験"), 42);
    CHECK(property(h, L"COUNT", L"#-2"), 43);
    CHECK(property(h, L"EXPAND", L"#%%TEMP%\\bin"), 44);
    CHECK(property(h, L"BYTES", L"#x00ADF0"), 45);
    CHECK(property(h, L"FOLDER", L"C:\\Inchiki\\Old Product\\"), 46);
    CHECK(property(h, L"MISSING", L"keep"), 47);
    CHECK(property(h, L"INDIRECT", L"#-2"), 48);
    CHECK(property(h, L"EXTRA", L""), 49);
    CHECK(RemoveDirectoryW(folder), 50);
    CHECK(!MsiSetPropertyW(h, L"FOLDER", 0), 51);
    CHECK(!MsiDoActionA(h, "AppSearch") && property(h, L"FOLDER", L""), 52);
    // A final, unsupported QWORD value must not commit the other changes.
    Q big = 1;
    CHECK(!RegSetValueExW(key, L"Unsupported", 0, 11, &big, sizeof(big)), 53);
    CHECK(!MsiSetPropertyW(h, L"MAJOR", L"unchanged"), 54);
    CHECK(MsiDoActionW(h, L"AppSearch") == 50, 55);
    CHECK(property(h, L"MAJOR", L"unchanged"), 56);
    CHECK(!RegCloseKey(key), 57);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    D h;
    D err = MsiOpenPackageW(L"D:\\Package.msi", &h);
    if (err) {
        append("open=");
        number(err);
        finish(1);
    }
    Q key = private_profile() ? fixture(h) : 0;
    err = MsiDoActionW(h, L"AppSearch");
    append("AppSearch=");
    number(err);
    if (!err && key) {
        verify(h, key);
        append(" registry=ok directory=ok rollback=ok");
    } else if (!err) {
        append(" major=");
        report(h, L"OSMAJORVERSION");
        append(" build=");
        report(h, L"OSBUILDNUMBER");
    }
    CHECK(!MsiCloseHandle(h), 11);
    CHECK(!MsiOpenPackageExW(L"D:\\Package.msi", 1, &h), 12);
    CHECK(MsiDoActionA(h, "AppSearch") == 5, 13);
    CHECK(!MsiCloseHandle(h), 14);
    CoUninitialize();
    finish(!!err);
}
