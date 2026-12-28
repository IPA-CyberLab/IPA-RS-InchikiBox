// Read only the published installer tables needed to plan file and
// service operations. Do not fetch commands, binaries, secrets or actions'
// arguments. Never call a setup action or execute product code.
#include "../msipkg/output.h"
static W value[160];
static void line(void) {
    D n = 0;
    append("\n");
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &n, 0) && n == pos, 80);
    pos = 0;
}
static void ok(D code, D at) {
    if (code) {
        pos = 0;
        append("error=");
        number(code);
        append(" step=");
        number(at);
        line();
        ExitProcess(at);
    }
}
static void text(const W *s) {
    while (*s) {
        CHECK(pos < sizeof(out) - 1, 81);
        out[pos++] = *s >= 32 && *s < 127 ? (char)*s : '?';
        s++;
    }
}
static void table(D db, const W *name, const W *sql, D fields) {
    append("@");
    text(name);
    int state = MsiDatabaseIsTablePersistentW(db, name);
    if (state == 2) {
        append(" absent");
        line();
        return;
    }
    CHECK(state == 1, 12);
    line();
    D view = 0;
    ok(MsiDatabaseOpenViewW(db, sql, &view), 13);
    ok(MsiViewExecute(view, 0), 14);
    for (D i = 0;; i++) {
        D row = 0, status = MsiViewFetch(view, &row);
        if (status == 259)
            break;
        ok(status, 15);
        CHECK(row && i < 128, 16);
        for (D j = 1; j <= fields; j++) {
            D n = sizeof(value) / sizeof(value[0]);
            ok(MsiRecordGetStringW(row, j, value, &n), 17);
            CHECK(n < sizeof(value) / sizeof(value[0]) && !value[n], 18);
            if (j > 1)
                append("\t");
            text(value);
        }
        ok(MsiCloseHandle(row), 19);
        line();
    }
    ok(MsiCloseHandle(view), 20);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    D db = 0;
    ok(MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 11);
    table(
        db, L"Upgrade",
        L"SELECT `UpgradeCode`,`VersionMin`,`VersionMax`,`Language`,`Attributes`,`ActionProperty` "
        L"FROM `Upgrade`",
        6);
    table(db, L"AppSearch", L"SELECT `Property`,`Signature_` FROM `AppSearch`", 2);
    table(db, L"RegLocator", L"SELECT `Signature_`,`Root`,`Type` FROM `RegLocator`", 3);
    ok(MsiCloseHandle(db), 22);
    CoUninitialize();
    ExitProcess(0);
}
