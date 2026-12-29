// Inspect prerequisite expressions without reading action bodies,
// arguments, descriptions or property values. Mask string literals.
#include "../msipkg/output.h"
static W value[4097];
static void output(D n) {
    int quoted = 0;
    for (D i = 0; i < n; i++) {
        W c = value[i];
        if (c == '"') {
            if (!quoted)
                append("<?>");
            quoted = !quoted;
        } else if (!quoted) {
            CHECK(pos < sizeof(out) - 1, 20);
            out[pos++] = c >= 32 && c < 127 ? (char)c : '?';
        }
    }
    D done = 0;
    append("\n");
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &done, 0) && done == pos, 21);
    pos = 0;
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    D db, view;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 11);
    int exists = MsiDatabaseIsTablePersistentW(db, L"LaunchCondition");
    if (exists == 1) {
        const W *query = L"SELECT `Condition` FROM `LaunchCondition`";
        CHECK(!MsiDatabaseOpenViewW(db, query, &view), 12);
        CHECK(!MsiViewExecute(view, 0), 13);
        for (D i = 0;; i++) {
            D row, r = MsiViewFetch(view, &row);
            if (r == 259)
                break;
            CHECK(!r && row && i < 128, 14);
            D n = sizeof(value) / sizeof(value[0]);
            CHECK(!MsiRecordGetStringW(row, 1, value, &n) && n < 4097 && !value[n], 15);
            number(i + 1);
            append(" ");
            output(n);
            CHECK(!MsiCloseHandle(row), 16);
        }
        CHECK(!MsiCloseHandle(view), 17);
    } else {
        CHECK(exists == 2, 18);
        append("absent");
        output(0);
    }
    CHECK(!MsiCloseHandle(db), 19);
    CoUninitialize();
    ExitProcess(0);
}
