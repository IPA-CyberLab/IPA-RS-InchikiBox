// Numeric observations for selected failures in our own MSI session.
// Compare error arguments with the test literals. Do not emit strings.
#define IGNORE_MACHINE 1
#include "../msispaceapi/api.h"
API D MsiGetTargetPathW(D, const W *, W *, D *);
API D MsiSetTargetPathW(D, const W *, const W *);
API D MsiSetComponentStateW(D, const W *, int);
typedef D (*Last)(void);
static Last last;
static const W missing[] = L"Missing";
static const W bad_column[] = L"SELECT `Missing` FROM `Feature`";
static const W bad_table[] = L"SELECT `Feature` FROM `Missing`";
static const W bad_sql[] = L"SELECT";
static const W *const known[] = {missing, bad_column, bad_table, bad_sql, L"Feature", L"Main"};
static D classify(D record, D i) {
    if (!record || !MsiRecordDataSize(record, i))
        return 0;
    for (D j = 0; j < sizeof(known) / sizeof(*known); j++)
        if (match(record, i, known[j]))
            return j + 1;
    return 9;
}
static void report(D result) {
    D r = last(), again = last();
    D n = r ? MsiRecordGetFieldCount(r) : 0;
    field(result);
    field(n + (again ? 100 : 0));
    field(n ? (D)MsiRecordGetInteger(r, 1) : 0);
    D args = 0;
    for (D i = 2; i <= 5; ++i)
        args = args * 10 + (i <= n ? classify(r, i) : 0);
    field(args);
    if (r)
        CHECK(!MsiCloseHandle(r), 19);
    if (again && again != r)
        CHECK(!MsiCloseHandle(again), 20);
}
static void inspect(Q module, const W *dir) {
    last = (Last)GetProcAddress(module, "MsiGetLastErrorRecord");
    if (!last) {
        field(0);
        field(GetLastError());
        return;
    }
    cost(h);
    int before, action;
    report(MsiGetFeatureStateW(h, missing, &before, &action));
    report(MsiGetComponentStateW(h, missing, &before, &action));
    report(MsiSetFeatureStateW(h, missing, 3));
    report(MsiSetComponentStateW(h, missing, 3));
    report(MsiGetFeatureCostW(h, missing, 0, 3, &action));
    W buf[64];
    D n = 64;
    report(MsiGetTargetPathW(h, missing, buf, &n));
    report(MsiSetTargetPathW(h, missing, dir));
    D db = MsiGetActiveDatabase(h);
    CHECK(db, 21);
    D view = 0;
    report(MsiDatabaseOpenViewW(db, bad_column, &view));
    report(MsiDatabaseOpenViewW(db, bad_table, &view));
    report(MsiDatabaseOpenViewW(db, bad_sql, &view));
    D code = MsiDatabaseOpenViewW(db, bad_column, &view);
    n = 64;
    CHECK(!MsiGetPropertyW(h, L"UILevel", buf, &n), 22);
    report(code);
    CHECK(MsiDatabaseOpenViewW(db, bad_column, &view) == code, 23);
    report(MsiGetFeatureStateW(h, L"Main", &before, &action));
    CHECK(MsiDatabaseOpenViewW(db, bad_column, &view) == code, 24);
    CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Feature` FROM `Feature`", &view), 25);
    report(0);
    report(MsiViewExecute(view, 0));
    CHECK(!MsiCloseHandle(view) && !MsiCloseHandle(db), 26);
}
