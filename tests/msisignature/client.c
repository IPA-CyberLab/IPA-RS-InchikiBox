// Read only the declarative file/parent metadata used by AppSearch.
#include "../msiloc/read.h"
static void list(D db, const W *query, D fields) {
    D view;
    CHECK(!MsiDatabaseOpenViewW(db, query, &view), 11);
    CHECK(!MsiViewExecute(view, 0), 12);
    for (D i = 0;; i++) {
        D row, code = MsiViewFetch(view, &row);
        if (code == 259)
            break;
        CHECK(!code && i < 256, 13);
        read_record(row, fields);
        CHECK(!MsiCloseHandle(row), 17);
    }
    CHECK(!MsiCloseHandle(view), 18);
}
void start(void) {
    D db;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 10);
    if (private_profile())
        list(db, L"SELECT * FROM `Signature`", 9);
    else
        list(db, L"SELECT * FROM `DrLocator`", 4);
    CHECK(!MsiCloseHandle(db), 18);
    ExitProcess(0);
}
