// Query one published MSI row per table, without running actions.
// Report presence only for account, password, and argument
// fields. Never turn the original property values into guest output.
#include "../msipkg/output.h"
static D open_single(D db, const W *sql, D *view) {
    D result, row;
    CHECK(!MsiDatabaseOpenViewW(db, sql, view), 12);
    CHECK(!MsiViewExecute(*view, 0), 13);
    CHECK(!MsiViewFetch(*view, &row) && row, 14);
    CHECK(MsiViewFetch(*view, &result) == 259, 15);
    return row;
}
static void present(D row, D index, const char *name) {
    append(name);
    number(!MsiRecordIsNull(row, index));
}
static void public_field(D row, D index, const char *name) {
    W buffer[256];
    D n = 256, special = 0;
    CHECK(!MsiRecordGetStringW(row, index, buffer, &n) && n < 256 && !buffer[n], 16);
    CHECK(n == MsiRecordDataSize(row, index), 17);
    for (D i = 0; i < n; i++)
        if (buffer[i] == '[' || buffer[i] == ']' || buffer[i] == '{' || buffer[i] == '}')
            special = 1;
    append(name);
    number(n);
    if (special)
        append("-formatted");
}
static void dependencies(D row) {
    W text[256];
    D n = 256;
    CHECK(!MsiRecordGetStringW(row, 3, text, &n) && n < 256 && !text[n], 22);
    append(" deps=");
    if (!n) {
        append("none");
        return;
    }
    // Never write arbitrary property values. Match only well-known
    // public service identifiers, ignoring ASCII case.
    static const char *const names[] = {
        "Dnscache", "iphlpsvc", "netprofm", "WinHttpAutoProxySvc", "Dhcp",
        "NlaSvc", "BFE", "Nsi", "Tcpip", "RpcSs", "netman", "Winmgmt"
    };
    D start = 0;
    for (D i = 0; i < n; ++i) {
        if (text[i] != '[' || i + 3 > n || text[i+1] != '~' || text[i+2] != ']')
            continue;
        if (start == i) {
            append(i + 3 == n ? "/end" : "/early");
            return;
        }
        const char *label = "other";
        for (D j = 0; j < sizeof names / sizeof names[0]; ++j) {
            const char *name = names[j];
            D k = 0;
            while (k < i - start && name[k] && (text[start+k] | 32) == (name[k] | 32))
                k++;
            if (k == i - start && !name[k])
                label = name;
        }
        if (start)
            append(",");
        append(label);
        i += 2;
        start = i + 1;
    }
    append("/short");
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    D db = 0, view = 0;
    CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 11);
    D row = open_single(db,
        L"SELECT `DisplayName`,`LoadOrderGroup`,`Dependencies`,`StartName`,`Password`,"
        L"`Arguments`,`Description` FROM `ServiceInstall`", &view);
    public_field(row, 1, "display=");
    present(row, 2, " group=");
    dependencies(row);
    present(row, 4, " account=");
    present(row, 5, " password=");
    present(row, 6, " args=");
    public_field(row, 7, " description=");
    CHECK(!MsiCloseHandle(row) && !MsiCloseHandle(view), 18);
    row = open_single(db, L"SELECT `Arguments` FROM `ServiceControl`", &view);
    present(row, 1, " control-args=");
    CHECK(!MsiCloseHandle(row) && !MsiCloseHandle(view) && !MsiCloseHandle(db), 19);
    CoUninitialize();
    finish(0);
}
