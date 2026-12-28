// The fixture has a two-row Metric table. Only an immutable view is used.
#include "../msipkg/output.h"
#include "../msidb/fixture.h"
API D MsiViewModify(D, int, D);
API int MsiViewGetErrorW(D, W *, D *);
static B image[3072];
static const W path[] = L"CheckCursor.msi";
static void field(const char *key, D v) {
    append(key);
    number(v);
}
static void read_error(D view, D size) {
    W name[32] = {0};
    int e = MsiViewGetErrorW(view, name, &size);
    field(",", e);
    field(",", size);
    field(",", name[0] == 'N'   ? 1
               : name[0] == 'D' ? 2
               : name[0] == 'T' ? 3
               : name[0] == 'L' ? 4
               : name[0]        ? 5
                                : 0);
}
// Query each transition with a fresh cursor to separate the side effects
// of fetching, refreshing, seeking and attempting a failed seek.
static D key(D row) {
    if (!row)
        return 0;
    if (match(row, 1, L"alpha"))
        return 1;
    if (match(row, 1, L"beta"))
        return 2;
    if (match(row, 1, L"gamma"))
        return 3;
    if (MsiRecordIsNull(row, 1))
        return 4;
    return 5;
}
static void fetch(D view, const char *label) {
    D next = 0;
    field(label, MsiViewFetch(view, &next));
    field(",", key(next));
    if (next)
        CHECK(!MsiCloseHandle(next), 33);
}
static void inspect(D db, D kind, const char *label) {
    D view = 0, row = MsiCreateRecord(4), first = 0;
    CHECK(row && !MsiDatabaseOpenViewW(db, L"SELECT * FROM `Metric`", &view), 30);
    CHECK(!MsiViewExecute(view, 0), 31);
    if (kind >= 2)
        CHECK(!MsiViewFetch(view, &first), 32);
    int mode = -1;
    if (kind == 2)
        mode = 0;
    if (kind == 5)
        mode = 8;
    if (kind >= 6)
        mode = 9;
    if (mode == 0 || mode == 8) {
        CHECK(!MsiCloseHandle(row), 34);
        row = first;
        first = 0;
    } else {
        const W *value = kind == 1 || kind == 3   ? L"beta"
                         : kind == 4 || kind >= 7 ? L"gamma"
                                                  : L"alpha";
        CHECK(!MsiRecordSetStringW(row, 1, value), 35);
        if (kind != 7)
            CHECK(!MsiRecordSetInteger(row, 3, 111), 36);
    }
    field(label, MsiViewModify(view, mode, row));
    field(",", key(row));
    field(",", MsiRecordGetInteger(row, 3) == 123456    ? 1
               : MsiRecordGetInteger(row, 3) == -654321 ? 2
               : MsiRecordGetInteger(row, 3) == 111     ? 3
                                                        : 0);
    if (kind >= 5)
        read_error(view, 32);
    fetch(view, ",");
    if (first)
        CHECK(!MsiCloseHandle(first), 37);
    CHECK(!MsiCloseHandle(row) && !MsiViewClose(view) && !MsiCloseHandle(view), 38);
}
void start(void) {
    CHECK(database_image(image, 512) == sizeof(image), 8);
    Q h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    D n = 0;
    CHECK(h != ~0ull && WriteFile(h, image, sizeof(image), &n, 0) && n == sizeof(image) &&
              CloseHandle(h),
          9);
    D db = 0;
    CHECK(!MsiOpenDatabaseW(path, 0, &db), 10);
    inspect(db, 0, "a=");
    inspect(db, 1, " b=");
    inspect(db, 2, " refresh=");
    inspect(db, 3, " seek=");
    inspect(db, 4, " miss=");
    inspect(db, 5, " check=");
    inspect(db, 6, " duplicate=");
    inspect(db, 7, " absent=");
    inspect(db, 8, " fresh=");
    CHECK(!MsiCloseHandle(db) && DeleteFileW(path), 19);
    finish(0);
}
