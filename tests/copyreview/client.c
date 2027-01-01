// The read-only reader never receives the random input, only the volume.
#include "../copyjournal/api.h"
static unsigned char source[Size], data[Size];
static void readback(const W *path, unsigned char *buf, D expected) {
    Q h = CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0);
    Q size;
    CHECK(h != ~0ull && GetFileSizeEx(h, &size) && size == expected, 1);
    D n;
    CHECK(ReadFile(h, buf, Size, &n, 0) && n == expected && CloseHandle(h), 2);
    for (D i = 0; i < n; i++)
        CHECK(buf[i] == source[i], 3);
}
void start(void) {
    CHECK(CreateFileW(L"削除.bin", 0x80000000, 7, 0, 3, 128, 0) == ~0ull && GetLastError() == 2, 4);
    readback(L"journal.bin", source, Size);
    readback(L"途中.bin", data, Prefix);
    readback(L"nested.bin", data, Size);
    readback(L"控え.bin", data, Size);
    Q out = GetStdHandle(-11);
    D n;
    for (D offset = 0; offset < Size; offset += n) {
        D part = Size - offset > 512 ? 512 : Size - offset;
        CHECK(WriteFile(out, data + offset, part, &n, 0) && n && n <= part, 5);
    }
    ExitProcess(0);
}
