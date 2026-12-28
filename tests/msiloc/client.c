// Inspect the key/value *names* declared by the installer, never their
// contents. No broker registry query, custom-action body or product code.
#include "read.h"
void start(void) {
    D db, view;
    int custom = private_profile();
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 10);
    const W *query = custom ? L"SELECT `Action`,`Type` FROM `CustomAction`"
                            : L"SELECT `Signature_`,`Root`,`Key`,`Name`,`Type` FROM `RegLocator`";
    CHECK(!MsiDatabaseOpenViewW(db, query, &view), 11);
    CHECK(!MsiViewExecute(view, 0), 12);
    for (D i = 0;; i++) {
        D row, code = MsiViewFetch(view, &row);
        if (code == 259)
            break;
        CHECK(!code && i < 256, 13);
        read_record(row, custom ? 2 : 5);
        CHECK(!MsiCloseHandle(row), 17);
    }
    CHECK(!MsiCloseHandle(view) && !MsiCloseHandle(db), 18);
    ExitProcess(0);
}
