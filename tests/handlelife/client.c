// Reopening a file is independent of duplicating an open file. No use
// of closed handle values, which a native kernel may already have reused.
#include "../pipes/base.h"
typedef long long Offset;
API H GetCurrentProcess(void);
API H GetStdHandle(U);
API int DuplicateHandle(H, H, H, H *, U, int, U);
API int SetFilePointerEx(H, Offset, Offset *, U);
API int DeleteFileW(const W *);
API int CreatePipe(H *, H *, H, U);
static const W path[] = L"読み直し.bin";
static U record[96];
static H copy(H original) {
    H me = GetCurrentProcess(), h = 0;
    CHECK(DuplicateHandle(me, original, me, &h, 0, 0, 2) && h && h != original, 3);
    return h;
}
static U where(H h) {
    Offset p = -1;
    CHECK(SetFilePointerEx(h, 0, &p, 1) && p >= 0 && p < 256, 4);
    return (U)p;
}
static void cycle(U i, U *values) {
    H first = CreateFileW(path, 0xc0000000u, 3, 0, 2, 128, 0);
    CHECK(first != BAD, 1);
    U n = 0;
    CHECK(WriteFile(first, &i, 4, &n, 0) && n == 4, 2);
    H shared = copy(first);
    CHECK(CloseHandle(first), 5);
    H second = CreateFileW(path, 0x80000000u, 3, 0, 3, 128, 0);
    CHECK(second != BAD, 6);
    U got = ~0u;
    values[0] += where(shared);
    values[1] += where(second);
    CHECK(ReadFile(second, &got, 4, &n, 0) && n == 4 && got == i, 7);
    values[2] += got;
    CHECK(SetFilePointerEx(shared, 1, 0, 0), 8);
    values[3] += where(second);
    CHECK(where(shared) == 1 && CloseHandle(second) && CloseHandle(shared), 9);
    H event = CreateEventW(0, 0, 0, 0);
    CHECK(event, 10);
    H other = copy(event);
    CHECK(SetEvent(event) && CloseHandle(event), 11);
    values[4] += WaitForSingleObject(other, 0);
    values[5] += WaitForSingleObject(other, 0);
    CHECK(CloseHandle(other), 12);
    H rx = 0, tx = 0;
    CHECK(CreatePipe(&rx, &tx, 0, 0), 13);
    values[6] += GetFileType(rx);
    CHECK(WriteFile(tx, &got, 4, &n, 0) && n == 4 && CloseHandle(tx), 14);
    got = ~0u;
    CHECK(ReadFile(rx, &got, 4, &n, 0) && n == 4 && got == i && CloseHandle(rx), 15);
    values[7] += got;
}
void start(void) {
    for (U i = 0; i < 192; i++)
        cycle(i + 1, &record[i / 16 * 8]);
    CHECK(DeleteFileW(path), 16);
    U n;
    CHECK(WriteFile(GetStdHandle(-11), record, sizeof record, &n, 0) && n == sizeof record, 17);
    ExitProcess(0);
}
