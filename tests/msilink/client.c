// No LoadLibrary, GetProcAddress or call through an address from the
// package. Use the read-only inspector in the single-client test mode.
#include "../msipkg/output.h"
API D IbInspectMsiBinaryW(D, const W *, void *, D);
static struct {
    D machine, bytes, image, sections, modules, imports, missing, ordinal;
    D delay, certificate, omitted, used;
    char gaps[32768 - 48];
} report;
_Static_assert(sizeof(report) == 32768, "private inspection wire size");
static void field(const char *name, D value) {
    append(name);
    number(value);
}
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
    if (status) {
        field("inspect=", status);
        finish(1);
    }
    field("machine=", report.machine);
    field(" bytes=", report.bytes);
    field(" image=", report.image);
    field(" sections=", report.sections);
    field(" modules=", report.modules);
    field(" imports=", report.imports);
    field(" missing=", report.missing);
    field(" ordinal=", report.ordinal);
    field(" delay=", report.delay);
    field(" certificate=", report.certificate);
    field(" omitted=", report.omitted);
    append("\n");
    D written;
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 15);
    for (D i = 0; i < report.used;) {
        D n = report.used - i;
        if (n > 512)
            n = 512;
        CHECK(WriteFile(GetStdHandle(-11), report.gaps + i, n, &written, 0) && written == n, 16);
        i += n;
    }
    ExitProcess(0);
}
