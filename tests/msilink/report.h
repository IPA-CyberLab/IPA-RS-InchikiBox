#include "../msipkg/output.h"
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
static void print_report(D status) {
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
