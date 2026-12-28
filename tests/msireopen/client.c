// Verify second and third reads of the same original six-object catalog
// after all referring records and the view have gone away.
#include "../msipkg/output.h"
API D MsiRecordReadStream(D, D, B *, D *);
void start(void) {
    D expected[6] = {2560, 3, 4, 5, 6, 7};
    D total = 0;
    for (D pass = 0; pass < 3; pass++) {
        D db, v, row, end;
        CHECK(!MsiOpenDatabaseW(L"D:\\Package.msi", 0, &db), 10);
        CHECK(!MsiDatabaseOpenViewW(db, L"SELECT `Data` FROM `Binary`", &v), 11);
        CHECK(!MsiViewExecute(v, 0), 12);
        CHECK(!MsiCloseHandle(db), 13);
        for (D i = 0; i < 6; i++) {
            D status = MsiViewFetch(v, &row);
            if (status) {
                append("pass=");
                number(pass + 1);
                append(" index=");
                number(i);
                append(" status=");
                number(status);
                finish(14);
            }
            CHECK(MsiRecordDataSize(row, 1) == expected[i], 15);
            B b;
            D n = 1;
            CHECK(!MsiRecordReadStream(row, 1, &b, &n) && n == 1 && b == (i ? '0' + i : 'M'), 16);
            CHECK(!MsiCloseHandle(row), 17);
            total += expected[i];
        }
        CHECK(MsiViewFetch(v, &end) == 259 && !MsiCloseHandle(v), 18);
    }
    append("opened=18 bytes=");
    number(total);
    finish(0);
}
