// Read only fresh selection state and declared column shapes. Do not
// invoke INSTALL, retrieve command lines, or print paths or values.
#include "../msipkg/output.h"
API D MsiDoActionW(D, const W *);
API D MsiGetComponentStateW(D, const W *, int *, int *);
static W field[4097];
static D get(D row, D i) {
    D n = 4097;
    CHECK(!MsiRecordGetStringW(row, i, field, &n) && n < 4097 && !field[n], 21);
    return n;
}
static void line(void) {
    D n;
    append("\n");
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &n, 0) && n == pos, 22);
    pos = 0;
}
static void shape(D row, D col) {
    D n = get(row, col), mask = 0;
    for (D i = 0; i < n; ++i) {
        W c = field[i];
        if (c == '[' && i + 1 < n)
            mask |= field[i + 1] == '#' ? 2 : field[i + 1] == '~' ? 4 : 1;
        if (c == '[' && i + 1 < n && field[i + 1] == '!')
            mask |= 64;
        if (c == '[' && i + 1 < n && field[i + 1] == '$')
            mask |= 128;
        if (c == '{' || c == '}')
            mask |= 8;
    }
    if (n && field[0] == '#')
        mask |= 16;
    if (n && (field[0] == '*' || field[0] == '+' || field[0] == '-' ||
              field[0] == '!' || field[0] == '='))
        mask |= 32;
    number(n);
    append("/");
    number(mask);
}
// Query only the named stream's size. A missing stream is distinct from
// an empty Icon_ field. Do not copy any icon data out of the catalog.
static void icon_size(D db) {
    if (!field[0])
        return;
    W key[63] = L"Icon.";
    D i = 0;
    while (field[i]) {
        CHECK(i < 57, 29);
        key[5 + i] = field[i];
        i++;
    }
    if (i >= 4 && same(field + i - 4, L".ico"))
        append("i");
    if (i >= 4 && same(field + i - 4, L".exe"))
        append("e");
    D v, row, arg = MsiCreateRecord(1);
    CHECK(arg && !MsiRecordSetStringW(arg, 1, key), 30);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT Data FROM _Streams WHERE Name=?", &v), 31);
    CHECK(!MsiViewExecute(v, arg), 32);
    D status = MsiViewFetch(v, &row);
    append(":");
    if (status == 259)
        append("-");
    else {
        CHECK(!status, 33);
        number(MsiRecordDataSize(row, 1));
        CHECK(!MsiCloseHandle(row), 34);
    }
    CHECK(!MsiCloseHandle(arg) && !MsiCloseHandle(v), 35);
}
static void formatted_size(D h) {
    D arg = MsiCreateRecord(0), n = 4097;
    CHECK(arg && !MsiRecordSetStringW(arg, 0, field), 36);
    D status = MsiFormatRecordW(h, arg, field, &n);
    append(":");
    number(status);
    append("/");
    number(n);
    CHECK(!MsiCloseHandle(arg), 37);
}
static void scan(D h, D db, const W *table, const char *tag, const W *sql, const char *layout) {
    if (MsiDatabaseIsTablePersistentW(db, table) == 2)
        return;
    D v;
    D status = MsiDatabaseOpenViewW(db, sql, &v);
    append(tag);
    if (status) {
        append(" error=");
        number(status);
        line();
        ExitProcess(16);
    }
    CHECK(!MsiViewExecute(v, 0), 23);
    D total = 0, active = 0;
    for (;;) {
        D row;
        status = MsiViewFetch(v, &row);
        if (status == 259)
            break;
        CHECK(!status && total++ < 512, 24);
        int a = 0, b = 0;
        if (*layout == 'c') {
            CHECK(get(row, 1) && !MsiGetComponentStateW(h, field, &a, &b) && a == 2, 25);
            if (b != 3) {
                CHECK(b == -1 && !MsiCloseHandle(row), 26);
                continue;
            }
        }
        active++;
        append(" ");
        for (D i = *layout == 'c'; layout[i]; i++) {
            if (i && layout[i - 1] != 'c')
                append(",");
            if (layout[i] == 'n')
                number(MsiRecordGetInteger(row, i + 1));
            else {
                shape(row, i + 1);
                if (layout[i] == 'i')
                    icon_size(db);
                if (layout[i] == 't')
                    formatted_size(h);
            }
        }
        CHECK(!MsiCloseHandle(row), 27);
        if (pos >= 320) {
            line();
            append(tag);
        }
    }
    append(" selected=");
    number(active);
    append("/");
    number(total);
    line();
    CHECK(!MsiCloseHandle(v), 28);
}
void start(void) {
    D h;
    CHECK(!CoInitializeEx(0, 2) && !MsiOpenPackageW(L"D:\\Package.msi", &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki"), 11);
    const W *arg = 0;
    for (const W *p = GetCommandLineW(); *p; p++)
        if (*p == ' ')
            arg = p + 1;
    if (arg && *arg == '+') {
        CHECK(!MsiDoActionW(h, L"AppSearch"), 18);
        arg++;
    }
    if (arg && *arg) {
        W key[73];
        D i = 0;
        for (; arg[i] && arg[i] != '='; i++) {
            CHECK(i < 72, 12);
            key[i] = arg[i];
        }
        key[i] = 0;
        CHECK(i && arg[i] == '=' && !MsiSetPropertyW(h, key, arg + i + 1), 13);
    }
    CHECK(!MsiDoActionW(h, L"CostInitialize") && !MsiDoActionW(h, L"FileCost") &&
          !MsiDoActionW(h, L"CostFinalize"), 14);
    D db = MsiGetActiveDatabase(h);
    CHECK(db, 15);
    scan(h, db, L"File", "files",
         L"SELECT `Component_`,`Attributes`,`Version`,`Language` FROM `File`", "cnss");
    scan(h, db, L"RemoveRegistry", "remove-reg",
         L"SELECT `Component_`,`Root`,`Key`,`Name` FROM `RemoveRegistry`", "cnss");
    scan(h, db, L"RemoveFile", "remove-file",
         L"SELECT `Component_`,`InstallMode`,`FileName`,`DirProperty` FROM `RemoveFile`", "cnss");
    scan(h, db, L"CreateFolder", "folders",
         L"SELECT `Component_`,`Directory_` FROM `CreateFolder`", "cs");
    scan(h, db, L"Shortcut", "shortcuts",
         L"SELECT `Component_`,`Directory_`,`Name`,`Target`,`Icon_` FROM `Shortcut`", "cssti");
    scan(h, db, L"Shortcut", "link-options",
         L"SELECT `Component_`,`Arguments`,`Description`,`Hotkey`,`IconIndex`,`ShowCmd`,`WkDir`"
         L" FROM `Shortcut`", "cssnnns");
    scan(h, db, L"Registry", "registry",
         L"SELECT `Component_`,`Root`,`Key`,`Name`,`Value` FROM `Registry`", "cnsss");
    scan(h, db, L"Environment", "environment",
         L"SELECT `Component_`,`Name`,`Value` FROM `Environment`", "css");
    scan(h, db, L"MsiLockPermissionsEx", "rights",
         L"SELECT `Table`,`Condition` FROM `MsiLockPermissionsEx`", "ss");
    scan(h, db, L"MsiFileHash", "hash",
         L"SELECT `Options` FROM `MsiFileHash`", "n");
    CHECK(!MsiCloseHandle(db) && !MsiCloseHandle(h), 17);
    CoUninitialize();
    ExitProcess(0);
}
