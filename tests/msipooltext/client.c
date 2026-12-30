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
// Record bounds and truncation without reading past our initialized buffer.
// Distinguish a fetched string in a CP932 database from a W API assignment.
static void sample(D row, D field, D n) {
    W text[13];
    for (D i = 0; i < 13; i++)
        text[i] = 0xffff;
    note(MsiRecordGetStringW(row, field, text, &n));
    note(n);
    D zero = 0, changed = 0;
    while (zero < 13 && text[zero])
        zero++;
    for (D i = 0; i < 13; i++)
        if (text[i] != 0xffff)
            changed |= 1u << i;
    note(zero);
    note(changed);
}
static void inspect_label(const W *path) {
    D db = 0, view = 0, row = 0;
    checked(MsiOpenDatabaseW(path, 0, &db), 50);
    checked(MsiDatabaseOpenViewW(
                db, L"SELECT `Title`,`Description` FROM `Feature` WHERE `Feature`='Main'", &view),
            51);
    checked(MsiViewExecute(view, 0), 52);
    checked(MsiViewFetch(view, &row), 53);
    for (D k = 1; k <= 2; k++) {
        note(MsiRecordDataSize(row, k));
        static const D capacity[] = {0, 2, 3, 5, 6, 11};
        for (D j = 0; j < 6; j++)
            sample(row, k, capacity[j]);
    }
    for (D k = 1; k <= 2; k++) {
        checked(MsiRecordSetStringW(row, k, k == 1 ? L"メモ" : L"日本語メモ"), 54);
        note(MsiRecordDataSize(row, k));
        sample(row, k, k == 1 ? 3 : 6);
        sample(row, k, 11);
    }
    CHECK(!MsiCloseHandle(row) && !MsiViewClose(view) && !MsiCloseHandle(view) &&
              !MsiCloseHandle(db),
          55);
}
void start(void) {
    W path[512], title[12], help[12];
    static const W file[] = L"PrivateLabels.msi";
    CHECK(!CoInitializeEx(0, 2), 1);
    create(file, package, sizeof(package));
    D size = GetFullPathNameW(file, 512, path, 0), h = 0;
    if (!size || size >= 512)
        ExitProcess((GetLastError() << 8) | 59);
    inspect_label(path);
    checked(MsiOpenPackageExW(path, 1, &h), 60);
    D a = 42, n = 12, m = 12;
    note(MsiGetFeatureInfoW(h, L"Main", &a, title, &n, help, &m));
    note(a);
    note(n);
    note(m);
    static const W keys[][10] = {L"Source",   L"Follow",    L"Advertise",
                                 L"Required", L"Supported", L"Combined"};
    for (D i = 0; i < 6; i++) {
        a = 42;
        note(MsiGetFeatureInfoW(h, keys[i], &a, 0, 0, 0, 0));
        note(a);
    }
    D status = MsiCloseHandle(h);
    finish_feature_trace(fields, used, status ? (status << 8) | 61 : 0);
}
