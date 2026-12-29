// Query declared permissions without installing, opening target files,
// or printing private names, raw descriptors, property values or SIDs.
#include "../msipkg/output.h"
API int ConvertStringSecurityDescriptorToSecurityDescriptorW(const W *, D, void **, D *);
API int GetSecurityDescriptorControl(const void *, W *, D *);
API Q LocalFree(Q);
API D MsiDoActionW(D, const W *);
API D MsiGetComponentStateW(D, const W *, int *, int *);
static W field[4097], key[73];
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
static D open(D db, const W *sql) {
    D view;
    CHECK(!MsiDatabaseOpenViewW(db, sql, &view) && !MsiViewExecute(view, 0), 23);
    return view;
}
static D next(D view) {
    D row, status = MsiViewFetch(view, &row);
    if (status == 259)
        return 0;
    CHECK(!status && row, 24);
    return row;
}
static void target(D h, D db, const W *sql) {
    D view = open(db, sql), r, matches = 0;
    while ((r = next(view))) {
        get(r, 1);
        if (same(field, key)) {
            int old, state;
            get(r, 2);
            CHECK(!MsiGetComponentStateW(h, field, &old, &state), 30);
            append(" state=");
            number(state);
            matches++;
        }
        CHECK(!MsiCloseHandle(r), 31);
    }
    CHECK(!MsiCloseHandle(view), 32);
    append(" matches=");
    number(matches);
}
static void mask(const W *s, D n) {
    static const struct {
        W a, b;
        D bit;
    } rights[] = {
        {'C','C',1}, {'D','C',2}, {'L','C',4}, {'S','W',8}, {'R','P',16},
        {'W','P',32}, {'D','T',64}, {'L','O',128}, {'C','R',256},
        {'S','D',65536}, {'R','C',131072}, {'W','D',262144}, {'W','O',524288},
        {'F','A',0x1f01ff}, {'F','R',0x120089}, {'F','W',0x120116}, {'F','X',0x1200a0},
        {'G','A',0x10000000}, {'G','R',0x80000000}, {'G','W',0x40000000}, {'G','X',0x20000000}
    };
    D value = 0;
    if (n > 2 && n <= 10 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        for (D i = 2; i < n; i++) {
            W c = s[i];
            D v = c >= '0' && c <= '9' ? c - '0' :
                  c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                  c >= 'A' && c <= 'F' ? c - 'A' + 10 : 16;
            if (v > 15) {
                append("?");
                return;
            }
            value = value * 16 + v;
        }
        if (value & ~0x1f01ffu)
            append("?");
        else
            number(value);
        return;
    }
    for (D i = 0; i < n; i += 2) {
        D k = 0;
        while (k < sizeof rights / sizeof *rights &&
               (s[i] != rights[k].a || s[i + 1] != rights[k].b))
            ++k;
        if (k == sizeof rights / sizeof *rights) {
            append("?");
            return;
        }
        value |= rights[k].bit;
    }
    number(value);
}
static void descriptor(D n) {
    D ace = 0, formatted = 0, protected = 0;
    append(" length=");
    number(n);
    for (D i = 0; i < n; ++i) {
        ace += field[i] == '(';
        formatted += field[i] == '[';
        if (i + 2 < n && field[i] == 'D' && field[i + 1] == ':' && field[i + 2] == 'P')
            protected = 1;
    }
    append(" ace=");
    number(ace);
    append(" protected=");
    number(protected);
    append(" substituted=");
    number(formatted);
    if (!formatted) {
        void *sd = 0;
        D revision = 0;
        W control = 0;
        CHECK(ConvertStringSecurityDescriptorToSecurityDescriptorW(field, 1, &sd, 0) &&
              GetSecurityDescriptorControl(sd, &control, &revision) && revision == 1, 35);
        CHECK(!LocalFree((Q)sd), 36);
        append(" control=");
        number(control);
    }
    // Only describe known access-control tokens. Omit private trustees,
    // raw SIDs, GUIDs and arbitrary masks.
    if (ace > 10 || formatted)
        return;
    for (D i = 0; i < n; ++i) {
        if (field[i] != '(')
            continue;
        append(" ");
        static const W *const known[] = {
            L"A", L"D", L"OI", L"CI", L"OICI", L"CIOI", L"IO", L"OICIIO", L"CIOIIO",
            L"GA", L"GR", L"GX", L"GRGX", L"FA", L"FR", L"FRFX", L"KA", L"KR",
            L"SY", L"BA", L"BU", L"AU", L"WD", L"CO", L"LS", L"NS", L"AC", L"IU", L"SU", L"PU", L"AN", L"BG", L"ED", L"NU", L"RD"};
        D start = i + 1, index = 0;
        for (D j = start; j < n; ++j) {
            W end = field[j];
            if (end != ';' && end != ')')
                continue;
            if (j > start && index == 2)
                mask(field + start, j - start);
            else if (j > start) {
                field[j] = 0;
                D k = 0;
                while (k < sizeof known / sizeof *known && !same(field + start, known[k]))
                    k++;
                if (j - start >= 8 || k == sizeof known / sizeof *known)
                    append("?");
                else {
                    char part[8];
                    for (D l = 0; l <= j - start; ++l)
                        part[l] = (char)known[k][l];
                    append(part);
                }
                field[j] = end;
            }
            if (end == ')')
                break;
            ++index;
            append("/");
            start = j + 1;
        }
    }
}
void start(void) {
    D h;
    CHECK(!CoInitializeEx(0, 2) && !MsiOpenPackageW(L"D:\\Package.msi", &h), 10);
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki"), 11);
    const W *arg = GetCommandLineW();
    while (*arg && *arg != ' ') ++arg;
    if (*arg)
        CHECK(!MsiDoActionW(h, L"AppSearch"), 12);
    while (*arg) {
        D i = 0;
        ++arg;
        while (arg[i] && arg[i] != '=') {
            CHECK(i < 72, 13);
            key[i] = arg[i];
            i++;
        }
        key[i] = 0;
        CHECK(i && arg[i] == '=' && (arg[i+1] == '0' || arg[i+1] == '1') &&
              (!arg[i+2] || arg[i+2] == ' '), 14);
        CHECK(!MsiSetPropertyW(h, key, arg[i+1] == '0' ? L"0" : L"1"), 15);
        arg += i + 2;
    }
    CHECK(!MsiDoActionW(h, L"CostInitialize") && !MsiDoActionW(h, L"FileCost") &&
          !MsiDoActionW(h, L"CostFinalize"), 16);
    D db = MsiGetActiveDatabase(h);
    CHECK(db, 17);
    D v = open(db, L"SELECT `LockObject`,`Table`,`Condition`,`SDDLText` FROM `MsiLockPermissionsEx`"), row;
    D count = 0;
    while ((row = next(v))) {
        CHECK(++count <= 64, 18);
        D n = get(row, 1);
        CHECK(n && n <= 72, 19);
        for (D i = 0; i <= n; ++i)
            key[i] = field[i];
        get(row, 2);
        if (same(field, L"CreateFolder")) {
            append("folder");
            target(h, db, L"SELECT `Directory_`,`Component_` FROM `CreateFolder`");
        } else if (same(field, L"ServiceInstall")) {
            append("service");
            target(h, db, L"SELECT `ServiceInstall`,`Component_` FROM `ServiceInstall`");
        } else if (same(field, L"File")) {
            append("file");
            target(h, db, L"SELECT `File`,`Component_` FROM `File`");
        } else if (same(field, L"Registry")) {
            append("registry");
            target(h, db, L"SELECT `Registry`,`Component_` FROM `Registry`");
        } else append("unknown");
        n = get(row, 3);
        append(" condition=");
        number(n ? MsiEvaluateConditionW(h, field) : 2);
        descriptor(get(row, 4));
        line();
        CHECK(!MsiCloseHandle(row), 33);
    }
    CHECK(!MsiCloseHandle(v) && !MsiCloseHandle(db) && !MsiCloseHandle(h), 34);
    CoUninitialize();
    ExitProcess(0);
}
