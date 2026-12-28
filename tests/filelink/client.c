// This process only reads a guest file. The inspected file never enters
// the loader, regardless of the advertised architecture or import list.
#include "../msilink/report.h"
API D IbInspectFile(Q, void *, D);
void start(void) {
    const W *path = GetCommandLineW();
    int quoted = 0;
    while (*path) {
        if (*path == '"')
            quoted = !quoted;
        if (*path == ' ' && !quoted)
            break;
        path++;
    }
    CHECK(*path && *++path, 10);
    // Exercise broker read rights on a real open file. The size query
    // itself should succeed even if the caller only has metadata access.
    D access = 0x80000000u;
    if (*path == '!') {
        access = 0x80;
        path++;
    }
    Q file = CreateFileW(path, access, 1, 0, 3, 0x80, 0);
    CHECK(file != ~0ull, 11);
    CHECK(IbInspectFile(file, 0, sizeof report) == 87, 17);
    CHECK(IbInspectFile(file, &report, sizeof report - 1) == 122, 18);
    D status = IbInspectFile(file, &report, sizeof report);
    CHECK(IbInspectFile(file, &report, sizeof report) == 5, 12);
    if (!status)
        CHECK(report.used <= sizeof report.gaps && report.missing <= report.imports, 13);
    CHECK(CloseHandle(file), 14);
    print_report(status);
}
