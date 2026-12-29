// Public MSI declarations only. Never evaluates commands, reads secret
// properties, modifies the package or invokes a custom action.
#include "../msiloc/read.h"
static void query(D db, const W *table, const W *sql, D columns) {
    D view;
    int state = MsiDatabaseIsTablePersistentW(db, table);
    if (state == 2)
        return;
    CHECK(state == 1, 11);
    CHECK(!MsiDatabaseOpenViewW(db, sql, &view), 12);
    CHECK(!MsiViewExecute(view, 0), 13);
    for (D i = 0;; i++) {
        D row, code = MsiViewFetch(view, &row);
        if (code == 259)
            break;
        CHECK(!code && i < 512, 16);
        for (const W *p = table; *p; p++)
            out[pos++] = *p;
        append("\t");
        read_record(row, columns);
        CHECK(!MsiCloseHandle(row), 17);
    }
    CHECK(!MsiCloseHandle(view), 18);
}
void start(void) {
    D db;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 10);
    query(db, L"Feature",
          L"SELECT `Feature`,`Feature_Parent`,`Level`,`Directory_`,`Attributes` FROM `Feature`", 5);
    query(db, L"Condition", L"SELECT `Feature_`,`Level`,`Condition` FROM `Condition`", 3);
    query(db, L"FeatureComponents",
          L"SELECT `Feature_`,`Component_` FROM `FeatureComponents`", 2);
    query(db, L"Component", L"SELECT `Component`,`Attributes`,`Condition` FROM `Component`", 3);
    CHECK(!MsiCloseHandle(db), 19);
    ExitProcess(0);
}
