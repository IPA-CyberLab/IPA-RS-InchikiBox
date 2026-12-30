// Keep the stream and the record local to this test process. A size query,
// a zero-length read and a rewind are separate operations.
#include "../ucrtdll/api.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int CloseHandle(H);
API int DeleteFileW(const W *);
API D MsiCreateRecord(D);
API D MsiCloseHandle(D);
API D MsiRecordReadStream(D, D, char *, D *);
API D MsiRecordSetStreamW(D, D, const W *);
API D MsiRecordSetStringW(D, D, const W *);
API D MsiRecordSetInteger(D, D, int);
API D MsiRecordClearData(D);
API D MsiRecordDataSize(D, D);
static const W path[] = L"Position.dat";
static void observe(D row, D field, int data, D n) {
    char bytes[8] = {'1', '2', '3', '4', '5', '6', '7', '8'};
    note(MsiRecordReadStream(row, field, data ? bytes : 0, &n));
    note(n);
    D word = 0;
    for (D i = 0; i < 4; i++)
        word = word * 256 + (Byte)bytes[i];
    note(word);
    note(MsiRecordDataSize(row, field));
    CHECK(bytes[6] == '7' && bytes[7] == '8', 9);
}
void start(void) {
    H h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    CHECK(h != (H)-1, 1);
    D n = 0;
    CHECK(WriteFile(h, "abcdef", 6, &n, 0) && n == 6 && CloseHandle(h), 2);
    D row = MsiCreateRecord(2);
    CHECK(row, 3);
    observe(row, 1, 1, 4);
    observe(row, 1, 0, 4);
    note(MsiRecordSetStreamW(row, 1, 0));
    note(MsiRecordSetInteger(row, 1, 123));
    observe(row, 1, 1, 4);
    observe(row, 1, 0, 4);
    note(MsiRecordSetStreamW(row, 1, 0));
    note(MsiRecordSetStringW(row, 1, L"abc"));
    observe(row, 1, 1, 4);
    note(MsiRecordSetStreamW(row, 1, path));
    observe(row, 1, 0, 4);
    observe(row, 1, 1, 0);
    observe(row, 1, 1, 2);
    observe(row, 1, 0, 0);
    observe(row, 1, 1, 3);
    observe(row, 1, 1, 4);
    observe(row, 1, 1, 2);
    note(MsiRecordSetStreamW(row, 1, 0));
    observe(row, 1, 1, 1);
    observe(row, 1, 0, 1);
    observe(row, 2, 1, 1);
    observe(row, 3, 1, 1);
    note(MsiRecordClearData(row));
    observe(row, 1, 1, 4);
    note(MsiCloseHandle(row));
    observe(row, 1, 1, 4);
    CHECK(DeleteFileW(path), 4);
    finish();
}
