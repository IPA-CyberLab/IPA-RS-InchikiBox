// No LoadLibrary, GetProcAddress or call through an address from the
// package. Use the read-only inspector in the single-client test mode.
#include "report.h"
API D IbInspectMsiBinaryW(D, const W *, void *, D);
void start(void) {
    const W *key = GetCommandLineW();
    int quoted = 0;
    while (*key) {
        if (*key == '"')
            quoted = !quoted;
        if (*key == ' ' && !quoted)
            break;
        key++;
    }
    CHECK(*key && *++key, 10);
    D db;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 11);
    D status = IbInspectMsiBinaryW(db, key, &report, sizeof report);
    if (!status) {
        CHECK(IbInspectMsiBinaryW(db, key, &report, sizeof report) == 5, 12);
        CHECK(report.used <= sizeof report.gaps && report.missing <= report.imports, 13);
    }
    CHECK(!MsiCloseHandle(db), 14);
    print_report(status);
}
