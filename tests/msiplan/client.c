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
static int mode(const W *arg) {
    const W *s = GetCommandLineW();
    while (*s) {
        if (*s == ' ' && same(s + 1, arg))
            return 1;
        s++;
    }
    return 0;
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    D db = 0;
    ok(MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 11);
    if (mode(L"layout")) {
        table(db, L"Directory",
              L"SELECT `Directory`,`Directory_Parent`,`DefaultDir` FROM `Directory`", 3);
        table(db, L"Component",
              L"SELECT `Component`,`Directory_`,`Attributes`,`KeyPath` FROM `Component`", 4);
        table(db, L"File",
              L"SELECT `File`,`Component_`,`FileName`,`FileSize`,`Sequence` FROM `File`", 5);
    } else if (mode(L"steps")) {
        table(db, L"InstallExecuteSequence",
              L"SELECT `Sequence`,`Action` FROM `InstallExecuteSequence`", 2);
        table(db, L"AdminExecuteSequence",
              L"SELECT `Sequence`,`Action` FROM `AdminExecuteSequence`", 2);
    } else if (mode(L"types")) {
        table(db, L"CustomAction", L"SELECT `Type` FROM `CustomAction`", 1);
        table(db, L"Feature", L"SELECT `Feature`,`Level` FROM `Feature`", 2);
    } else {
        table(db, L"ServiceInstall",
              L"SELECT `Name`,`ServiceType`,`StartType`,`ErrorControl`,`Component_` FROM "
              L"`ServiceInstall`",
              5);
        table(db, L"ServiceControl", L"SELECT `Name`,`Event`,`Wait` FROM `ServiceControl`", 3);
    }
    ok(MsiCloseHandle(db), 22);
    CoUninitialize();
    ExitProcess(0);
}
