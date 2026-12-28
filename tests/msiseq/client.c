// Exercise the documented action/sequence calls in a private session.
// Report only action status and version fields, never policy values.
#include "../msipkg/output.h"
API D MsiSequenceW(D, const W *, int);
API D MsiSequenceA(D, const char *, int);
API D MsiDoActionW(D, const W *);
API D MsiDoActionA(D, const char *);
static const W order[] = L"InstallExecuteSequence";
static int property(D h, const W *name, const W *expected) {
    W value[96];
    D n = 96;
    return !MsiGetPropertyW(h, name, value, &n) && n < 96 && same(value, expected);
}
static void report(D h, const W *name) {
    W value[48];
    D n = 48;
    CHECK(!MsiGetPropertyW(h, name, value, &n) && n < 48, 15);
    for (D i = 0; i < n; i++) {
        CHECK(value[i] >= 32 && value[i] < 127 && pos < sizeof(out), 16);
        out[pos++] = value[i];
    }
}
static void verify(D h) {
    CHECK(MsiSequenceW(h, order, 1) == 87, 20);
    CHECK(MsiSequenceA(0, "InstallExecuteSequence", 0) == 6, 21);
    CHECK(MsiSequenceW(h, L"OtherTable", 0) == 50, 22);
    CHECK(MsiDoActionA(h, "AbsentAction") == 1626, 23);
    CHECK(!MsiSetPropertyW(h, L"MAJOR", L"user"), 24);
    CHECK(!MsiSequenceA(h, "InstallExecuteSequence", 0), 25);
    CHECK(property(h, L"SAVED", L"user") && property(h, L"MAJOR", L"#10"), 26);
    CHECK(property(h, L"RESULT", L"user/#10/26300"), 27);
    CHECK(!MsiDoActionW(h, L"SaveInput") && property(h, L"SAVED", L"#10"), 28);
    CHECK(!MsiSetPropertyW(h, L"FAIL", L"1"), 29);
    CHECK(MsiSequenceW(h, order, 0) == 50, 30);
    CHECK(property(h, L"RESULT", L"#10/#10/26300"), 31);
    CHECK(!MsiSetPropertyW(h, L"FAIL", 0) && !MsiSetPropertyW(h, L"BLOCK", L"1"), 32);
    CHECK(MsiSequenceW(h, order, 0) == 1603, 33);
    CHECK(!MsiSetPropertyW(h, L"BLOCK", 0), 34);
    CHECK(!MsiSequenceW(h, order, 0), 35);
    append("sequence=ok sorted=ok skipped=ok blocked=ok");
}
void start(void) {
    D h;
    CHECK(!CoInitializeEx(0, 2), 10);
    CHECK(!MsiOpenPackageW(L"D:\\Package.msi", &h), 11);
    D status = 0;
    if (private_profile())
        verify(h);
    else {
        status = MsiSequenceW(h, order, 0);
        append("MsiSequence=");
        number(status);
        append(" major=");
        report(h, L"OSMAJORVERSION");
        append(" build=");
        report(h, L"OSBUILDNUMBER");
    }
    CHECK(!MsiCloseHandle(h), 12);
    CHECK(!MsiOpenPackageExW(L"D:\\Package.msi", 1, &h), 13);
    CHECK(MsiSequenceW(h, order, 0) == 5 && !MsiCloseHandle(h), 14);
    CoUninitialize();
    finish(!!status);
}
