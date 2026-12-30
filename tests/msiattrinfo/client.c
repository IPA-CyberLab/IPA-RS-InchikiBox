// Read only the public labels from an ignored-machine-state package.
// No action, service, deployment, file extraction, or product registration.
#include "../msifeaturetext/api.h"
#include <fixture.h>
API D GetFullPathNameW(const W *, D, W *, W **);
static D fields[96], used;
static void note(D v) {
    CHECK(used < 95, 10);
    fields[used++] = v;
}
// Check the localized row independently of the package session. Emit a
// partial trace on failure, including the operation that returned an error.
static void checked(D result, D step) {
    note(result);
    if (result)
        finish_feature_trace(fields, used, (result << 8) | step);
}
static void inspect_label(const W *path) {
    D db = 0, view = 0, row = 0, n = 8;
    W title[8] = {0};
    checked(MsiOpenDatabaseW(path, 0, &db), 50);
    checked(MsiDatabaseOpenViewW(
                db, L"SELECT `Title`,`Attributes` FROM `Feature` WHERE `Feature`='Main'", &view),
            51);
    checked(MsiViewExecute(view, 0), 52);
    checked(MsiViewFetch(view, &row), 53);
    checked(MsiRecordGetStringW(row, 1, title, &n), 54);
    note(n);
    note(title[0]);
    note(title[1]);
    note(MsiRecordGetInteger(row, 2));
    CHECK(!MsiCloseHandle(row) && !MsiViewClose(view) && !MsiCloseHandle(view) &&
              !MsiCloseHandle(db),
          55);
}
static void extras(D h, D n, D m) {
    W t[10], d[20];
    for (D i = 0; i < 10; i++)
        t[i] = '#';
    for (D i = 0; i < 20; i++)
        d[i] = '?';
    D a = 45;
    note(MsiGetFeatureInfoW(h, L"Extras", &a, t, &n, d, &m));
    note(a);
    note(n);
    note(m);
    note(t[0]);
    note(t[1]);
    note(t[4]);
    note(t[5]);
    note(t[6]);
    note(d[0]);
    note(d[1]);
    note(d[5]);
    note(d[13]);
    note(d[14]);
    note(d[15]);
}
void start(void) {
    W path[512];
    static const W file[] = L"PrivateLabels.msi";
    CHECK(!CoInitializeEx(0, 2), 1);
    create(file, package, sizeof(package));
    D size = GetFullPathNameW(file, 512, path, 0), h = 0;
    if (!size || size >= 512)
        ExitProcess((GetLastError() << 8) | 59);
    inspect_label(path);
    D opened = MsiOpenPackageExW(path, 1, &h);
    if (opened)
        finish_feature_trace(fields, used, (opened << 8) | 60);
    D a = 42, n = 0, m = 0;
    note(MsiGetFeatureInfoW(h, L"Main", &a, 0, 0, 0, 0));
    note(a);
    extras(h, 10, 20);
    extras(h, 5, 15);
    extras(h, 6, 2);
    extras(h, 2, 2);
    extras(h, 0, 0);
    note(MsiGetFeatureInfoA(h, "Extras", &a, 0, &n, 0, &m));
    note(a);
    note(n);
    note(m);
    char help[4] = {'?', '?', '?', '?'};
    m = 2;
    note(MsiGetFeatureInfoA(h, "Extras", 0, 0, 0, help, &m));
    note(m);
    note(help[0]);
    note(help[1]);
    note(help[2]);
    D status = MsiCloseHandle(h);
    finish_feature_trace(fields, used, status ? (status << 8) | 61 : 0);
}
