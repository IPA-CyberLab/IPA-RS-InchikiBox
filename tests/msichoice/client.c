// Inspect a private test package through a restricted query launcher.
// The optional last argument is [+][NAME=VALUE]. '+' performs AppSearch.
// No installation sequence, custom actions, file extraction or registration.
#include "../msipkg/output.h"
API D MsiDoActionW(D, const W *);
API D MsiGetFeatureStateW(D, const W *, int *, int *);
API D MsiGetComponentStateW(D, const W *, int *, int *);
static void line(void) {
    D n = 0;
    append("\n");
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &n, 0) && n == pos, 89);
    pos = 0;
}
static void require(D code, const char *stage, D failure) {
    if (code) {
        append(stage);
        append("=");
        number(code);
        line();
        ExitProcess(failure);
    }
}
static void rows(D h, D db, int feature) {
    D view, row, i;
    CHECK(!MsiDatabaseOpenViewW(db, feature ? L"SELECT `Feature` FROM `Feature`"
                                          : L"SELECT `Component` FROM `Component`", &view), 21);
    CHECK(!MsiViewExecute(view, 0), 22);
    for (i = 0;; i++) {
        D code = MsiViewFetch(view, &row);
        if (code == 259)
            break;
        CHECK(i < 64 && !code, 23);
        W key[80], test[92];
        D n = 80;
        CHECK(!MsiRecordGetStringW(row, 1, key, &n) && n && n < 80, 24);
        int current = 91, choice = 92;
        D status = feature ? MsiGetFeatureStateW(h, key, &current, &choice)
                           : MsiGetComponentStateW(h, key, &current, &choice);
        CHECK(!status && current == 2 && (choice == 3 || choice == -1), 25);
        append(feature ? "feature " : "component ");
        for (D j = 0; j < n; ++j) {
            CHECK(key[j] >= 33 && key[j] <= 126, 26);
            out[pos++] = key[j];
            test[j + 1] = key[j];
        }
        test[0] = feature ? '&' : '$';
        test[n + 1] = '=';
        test[n + 2] = '3';
        test[n + 3] = 0;
        CHECK(MsiEvaluateConditionW(h, test) == (choice == 3), 27);
        test[0] = feature ? '!' : '?';
        test[n + 2] = '2';
        CHECK(MsiEvaluateConditionW(h, test) == 1, 28);
        append(choice == 3 ? " local" : " unselected");
        line();
        CHECK(!MsiCloseHandle(row), 29);
    }
    CHECK(i && !MsiCloseHandle(view), 30);
}
void start(void) {
    D h = 0;
    CHECK(!CoInitializeEx(0, 2), 9);
    require(MsiOpenPackageW(L"D:\\Package.msi", &h), "open", 10);
    const W *cmd = GetCommandLineW(), *arg = 0;
    for (; *cmd; ++cmd)
        if (*cmd == ' ')
            arg = cmd + 1;
    CHECK(!MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki"), 11);
    if (arg && *arg == '+') {
        require(MsiDoActionW(h, L"AppSearch"), "search", 12);
        arg++;
    }
    if (arg && *arg) {
        W key[73];
        D n = 0;
        while (*arg && *arg != '=') {
            CHECK(n < 72, 13);
            key[n++] = *arg++;
        }
        CHECK(n && *arg == '=', 13);
        key[n] = 0;
        require(MsiSetPropertyW(h, key, arg + 1), "property", 14);
    }
    int current = 77, next = 78;
    CHECK(MsiGetFeatureStateW(h, L"Missing.Feature", &current, &next) == 1606, 15);
    require(MsiDoActionW(h, L"CostInitialize"), "initialize", 16);
    require(MsiDoActionW(h, L"FileCost"), "files", 17);
    require(MsiDoActionW(h, L"CostFinalize"), "finalize", 18);
    CHECK(MsiGetFeatureStateW(h, L"Missing.Feature", &current, &next) == 1606 &&
          current == 77 && next == 78, 19);
    D db = MsiGetActiveDatabase(h);
    CHECK(db, 20);
    rows(h, db, 1);
    rows(h, db, 0);
    CHECK(!MsiCloseHandle(db) && !MsiCloseHandle(h), 31);
    CoUninitialize();
    ExitProcess(0);
}
