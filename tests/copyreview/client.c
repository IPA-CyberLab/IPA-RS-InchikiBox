// The read-only reader never receives the random input, only the volume.
#include "../copyjournal/api.h"
static unsigned char source[Payload], data[Payload];
static void readback(const W *path, unsigned char *buf, int stopped) {
    Q h = CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0);
    Q size;
    CHECK(h != ~0ull && GetFileSizeEx(h, &size) && size == Size, 1);
    D n;
    CHECK(ReadFile(h, buf, Payload, &n, 0) && n == Payload, 2);
    for (D i = 0; i < n; i++)
        CHECK(buf[i] == (stopped ? 0 : source[i]), 3);
    unsigned char marker[2];
    CHECK(SetFilePointerEx(h, Prefix - 1, 0, 0) && ReadFile(h, marker, 2, &n, 0) && n == 2 &&
              marker[0] == (stopped ? 0 : 0x92) && marker[1] == (stopped ? 0 : 0x57),
          6);
    CHECK(SetFilePointerEx(h, Size - 1, 0, 0) && ReadFile(h, marker, 2, &n, 0) && n == 1 &&
              marker[0] == (stopped ? 0 : 0x92) && CloseHandle(h),
          7);
}
void start(void) {
    CHECK(CreateFileW(L"削除.bin", 0x80000000, 7, 0, 3, 128, 0) == ~0ull && GetLastError() == 2, 4);
    CHECK(CreateFileW(L"停止.bin", 0x80000000, 7, 0, 3, 128, 0) == ~0ull && GetLastError() == 2, 8);
    readback(L"journal.bin", source, 0);
    readback(L"開始.bin", data, 1);
    readback(L"nested.bin", data, 0);
    readback(L"控え.bin", data, 0);
    Q out = GetStdHandle(-11);
    D n;
    for (D offset = 0; offset < Payload; offset += n) {
        D part = Payload - offset > 512 ? 512 : Payload - offset;
        CHECK(WriteFile(out, data + offset, part, &n, 0) && n && n <= part, 5);
    }
    ExitProcess(0);
}
