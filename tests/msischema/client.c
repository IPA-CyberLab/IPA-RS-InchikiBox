// Show the public column names, storage kinds and key columns of one
// selected MSI table. No field contents or streams are requested.
#include "../msipkg/output.h"
static void fields(D row) {
    W text[96];
    D count = MsiRecordGetFieldCount(row);
    CHECK(count && count <= 32, 10);
    for (D i = 1; i <= count; i++) {
        D n = 96;
        CHECK(!MsiRecordGetStringW(row, i, text, &n) && n < 96, 11);
        append(" ");
        for (D j = 0; j < n; j++) {
            CHECK(pos < sizeof(out) - 1 && text[j] >= 32 && text[j] <= 126, 12);
            out[pos++] = text[j];
        }
    }
    append("\n");
    CHECK(!MsiCloseHandle(row), 13);
}
void start(void) {
    const W *cmd = GetCommandLineW(), *name = 0;
    for (; *cmd; cmd++)
        if (*cmd == ' ')
            name = cmd + 1;
    CHECK(name && name[0], 14);
    static W select[96] = L"SELECT * FROM `";
    D end = 15;
    for (D i = 0; name[i]; i++) {
        W c = name[i];
        CHECK((c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) && i < 64, 15);
        select[end++] = c;
    }
    select[end] = '`';
    D db, view, row;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 16);
    CHECK(!MsiDatabaseGetPrimaryKeysW(db, name, &row), 17);
    append("keys");
    fields(row);
    CHECK(!MsiDatabaseOpenViewW(db, select, &view), 18);
    CHECK(!MsiViewGetColumnInfo(view, 0, &row), 19);
    append("names");
    fields(row);
    CHECK(!MsiViewGetColumnInfo(view, 1, &row), 20);
    append("types");
    fields(row);
    CHECK(!MsiCloseHandle(view) && !MsiCloseHandle(db), 21);
    finish(0);
}
