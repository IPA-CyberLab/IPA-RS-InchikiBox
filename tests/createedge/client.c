// Unsupported settings must fail before a creation or rename takes effect.
#include "../filehandoff/api.h"
static const W path[] = L"edge.bin";
static void refuse(const Create *op, D error) {
    CHECK(CreateFile2(path, 0x40000000, 7, 1, op) == BAD && GetLastError() == error, 1);
    CHECK(GetFileAttributesW(path) == ~0u && GetLastError() == 2, 2);
}
void start(void) {
    Create o = {0};
    refuse(&o, 87);
    o.size = sizeof o;
    o.attributes = 0x40000000;
    refuse(&o, 50);
    o.attributes = 0;
    o.flags = 1;
    refuse(&o, 50);
    o.flags = 0;
    o.qos = 0x8000000;
    refuse(&o, 50);
    o.qos = 0;
    o.template = 13;
    refuse(&o, 50);
    o.template = 0;
    o.qos = 0x00110000;
    o.flags = 0x10000000;
    Q h = CreateFile2(path, 0x40000000, 7, 1, &o);
    CHECK(h != BAD && CloseHandle(h), 3);
    CHECK(!MoveFileWithProgressA("edge.bin", "other.bin", 0, 0, 0x40) && GetLastError() == 50, 4);
    CHECK(!MoveFileExW(path, L"other.bin", 4) && GetLastError() == 50, 5);
    CHECK(GetFileAttributesW(L"other.bin") == ~0u && GetLastError() == 2 && DeleteFileW(path), 6);
    ExitProcess(0);
}
