// Inspect only the declarative condition at one numeric sequence position.
// The query does not evaluate expressions or invoke any installer action.
#include "../msiloc/read.h"
void start(void) {
    D db, view, number = 0;
    const W *cmd = GetCommandLineW(), *arg = 0;
    for (; *cmd; cmd++)
        if (*cmd == ' ')
            arg = cmd + 1;
    CHECK(arg && *arg, 10);
    while (*arg) {
        CHECK(*arg >= '0' && *arg <= '9' && number <= 3276, 11);
        number = number * 10 + *arg++ - '0';
    }
    CHECK(number > 0 && number <= 32767, 12);
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 13);
    CHECK(!MsiDatabaseOpenViewW(
              db, L"SELECT `Sequence`,`Action`,`Condition` FROM `InstallExecuteSequence`", &view),
          14);
    CHECK(!MsiViewExecute(view, 0), 15);
    D found = 0;
    for (D i = 0;; i++) {
        D row, code = MsiViewFetch(view, &row);
        if (code == 259)
            break;
        CHECK(!code && i < 512, 16);
        if ((D)MsiRecordGetInteger(row, 1) == number) {
            read_record(row, 3);
            found++;
        }
        CHECK(!MsiCloseHandle(row), 17);
    }
    CHECK(!MsiCloseHandle(view) && !MsiCloseHandle(db), 18);
    ExitProcess(!found);
}
