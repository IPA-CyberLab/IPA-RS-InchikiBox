#include "../msipkg/api.h"
API Q GetStdHandle(D);
static char out[512];
static D pos;
static void append(const char *s) {
    while (*s) {
        CHECK(pos < sizeof(out), 90);
        out[pos++] = *s++;
    }
}
static void number(D n) {
    char buf[12];
    unsigned i = sizeof(buf);
    buf[--i] = 0;
    do {
        buf[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    append(buf + i);
}
static void finish(D code) {
    D written = 0;
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 91);
    ExitProcess(code);
}
// Ask the installer for documented, public deployment metadata only.
static const W path[] = L"D:\\Package.msi";
static W value[128];
static void require(D status, const char *operation) {
    if (!status)
        return;
    pos = 0;
    append(operation);
    append(" error ");
    number(status);
    finish(1);
}
static void close_handle(D handle) {
    require(MsiCloseHandle(handle), "Close");
}
static D query(D db, const W *sql) {
    D view = 0;
    require(MsiDatabaseOpenViewW(db, sql, &view), "OpenView");
    require(MsiViewExecute(view, 0), "Execute");
    return view;
}
static D next(D view) {
    D row = 0;
    D status = MsiViewFetch(view, &row);
    if (status == 259)
        return 0;
    require(status, "Fetch");
    CHECK(row, 21);
    return row;
}
static void display(D session, const W *field) {
    D n = 128;
    require(MsiGetPropertyW(session, field, value, &n), "Property");
    CHECK(n && n < 128 && !value[n], 22);
    for (unsigned i = 0; i < n; i++) {
        CHECK(pos < sizeof(out), 23);
        out[pos++] = value[i] >= 32 && value[i] < 127 ? value[i] : '?';
    }
}
static D count(D db, const W *table, const W *sql, int sum) {
    int state = MsiDatabaseIsTablePersistentW(db, table);
    if (state == 2)
        return 0;
    CHECK(state == 1, 24);
    D view = query(db, sql), rows = 0, row, size = 0;
    while ((row = next(view))) {
        if (sum) {
            int n = MsiRecordGetInteger(row, 1);
            CHECK(n >= 0 && (D)n <= ~0u - size, 25);
            size += n;
        }
        rows++;
        close_handle(row);
    }
    close_handle(view);
    number(rows);
    if (sum) {
        append(" bytes=");
        number(size);
    }
    return rows;
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    D db = 0;
    require(MsiOpenDatabaseW(path, 0, &db), "OpenDatabase");
    D view = query(db, L"SELECT `Value` FROM `Property` WHERE `Property`='ProductVersion'");
    close_handle(db);
    D row = next(view);
    CHECK(row && !next(view), 11);
    close_handle(view);
    D package = 0;
    require(MsiOpenPackageExW(path, 1, &package), "OpenPackageEx");
    append("product=");
    display(package, L"ProductName");
    append(" version=");
    display(package, L"ProductVersion");
    CHECK(match(row, 1, value), 12);
    close_handle(row);
    append(" language=");
    display(package, L"ProductLanguage");
    D n = 128;
    require(MsiGetPropertyW(package, L"OriginalDatabase", value, &n), "OriginalDatabase");
    CHECK(n < 128 && same(value, path), 13);
    db = MsiGetActiveDatabase(package);
    CHECK(db, 14);
    CHECK(!MsiSetPropertyW(package, L"ProductVersion", L"0.1.0"), 15);
    close_handle(package);
    append(" files=");
    CHECK(count(db, L"File", L"SELECT `FileSize` FROM `File`", 1), 16);
    append(" media=");
    CHECK(count(db, L"Media", L"SELECT `DiskId` FROM `Media`", 0), 17);
    append(" service-install=");
    if (!count(db, L"ServiceInstall", L"SELECT `ServiceInstall` FROM `ServiceInstall`", 0) &&
        MsiDatabaseIsTablePersistentW(db, L"ServiceInstall") == 2)
        append("absent");
    append(" service-control=");
    if (!count(db, L"ServiceControl", L"SELECT `ServiceControl` FROM `ServiceControl`", 0) &&
        MsiDatabaseIsTablePersistentW(db, L"ServiceControl") == 2)
        append("absent");
    close_handle(db);
    CoUninitialize();
    finish(0);
}
