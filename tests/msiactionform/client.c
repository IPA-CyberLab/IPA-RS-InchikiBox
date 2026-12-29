// Inspect declared MSI metadata in the read-only database. Never report
// operands, command lines, target values, binary data or source fields.
#include "../msipkg/output.h"
static W value[4096];
static D get(D row, D column) {
    D n = sizeof(value) / sizeof(*value);
    CHECK(!MsiRecordGetStringW(row, column, value, &n) && n < sizeof(value) / sizeof(*value), 21);
    CHECK(!value[n], 22);
    return n;
}
static void emit(void) {
    D n;
    append("\n");
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &n, 0) && n == pos, 23);
    pos = 0;
}
static void name(D row, D column) {
    D n = get(row, column);
    CHECK(n && n <= 72, 24);
    for (D i = 0; i < n; i++) {
        W c = value[i];
        CHECK((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
              (c >= 'a' && c <= 'z') || c == '_' || c == '.', 25);
        out[pos++] = c;
    }
}
static void describe(D row, D type) {
    if ((type & 63) != 51 && (type & 63) != 35)
        return;
    D n = get(row, 3), features = 0;
    for (D i = 0; i < n; i++) {
        W c = value[i];
        if (c == '[' && i + 1 < n) {
            W d = value[i + 1];
            features |= d == '#' ? 2 : d == '$' ? 4 : d == '!' ? 8 :
                        d == '%' ? 16 : d == '~' ? 32 : d == '\\' ? 64 : 1;
        }
        if (c == '{' || c == '}')
            features |= 128;
    }
    append(" format=");
    number(features);
}
void start(void) {
    D db, view;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 10);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Action`,`Type`,`Target` FROM `CustomAction`", &view), 11);
    CHECK(!MsiViewExecute(view, 0), 12);
    for (D i = 0;; i++) {
        D row, code = MsiViewFetch(view, &row);
        if (code == 259)
            break;
        CHECK(!code && i < 512, 13);
        name(row, 1);
        append(" type=");
        D type = MsiRecordGetInteger(row, 2);
        number(type);
        describe(row, type);
        emit();
        CHECK(!MsiCloseHandle(row), 17);
    }
    CHECK(!MsiCloseHandle(view) && !MsiCloseHandle(db), 18);
    ExitProcess(0);
}
