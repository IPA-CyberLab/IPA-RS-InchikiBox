// Only ask for PE layout metadata. Neither input enters the loader.
#include "../msipkg/output.h"
API D IbInspectMsiBinaryW(D, const W *, void *, D);
API D IbInspectFile(Q, void *, D);
static struct {
    D header[12];
    B gaps[32768 - 48];
    D fields[16];
} report;
_Static_assert(sizeof report == 32832, "extended inspection wire size");
static void field(const char *label, D value) {
    append(label);
    number(value);
}
void start(void) {
    const W *arg = GetCommandLineW();
    int quoted = 0;
    while (*arg) {
        if (*arg == '"')
            quoted = !quoted;
        if (*arg == ' ' && !quoted)
            break;
        arg++;
    }
    CHECK(*arg && *++arg, 10);
    D status;
    report.fields[0] = 0xffffffff;
    if (*arg == '@') {
        Q file = CreateFileW(arg + 1, 0x80000000u, 1, 0, 3, 0x80, 0);
        CHECK(file != ~0ull, 11);
        status = IbInspectFile(file, &report, sizeof report);
        CHECK(IbInspectFile(file, &report, sizeof report) == 5, 12);
        CHECK(CloseHandle(file), 14);
    } else {
        D db;
        CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 15);
        status = IbInspectMsiBinaryW(db, arg, &report, sizeof report);
        if (!status)
            CHECK(IbInspectMsiBinaryW(db, arg, &report, sizeof report) == 5, 16);
        CHECK(!MsiCloseHandle(db), 17);
    }
    if (status) {
        CHECK(report.fields[0] == 0xffffffff, 18);
        field("inspect=", status);
        finish(1);
    }
    const D *p = report.fields;
    CHECK(p[0] == (report.header[0] == 0x14c ? 0x10b : 0x20b), 19);
    CHECK(p[12] <= report.header[2] && p[13] == report.header[2] - p[12], 20);
    field("machine=", report.header[0]);
    field(" magic=", p[0]);
    field(" section=", p[1]);
    field(" raw=", p[2]);
    field(" subsystem=", p[3]);
    field(" flags=", p[4]);
    field(" directories=", p[5]);
    field(" imports=", p[6]);
    field(" iat=", p[7]);
    field(" exception=", p[8]);
    field(" reloc=", p[9]);
    field(" tls=", p[10]);
    field(" config=", p[11]);
    field(" zero=", p[12]);
    field(" dense=", p[13]);
    field(" issues=", p[14]);
    field(" debug=", p[15]);
    finish(0);
}
