// Observe same-volume renames while an existing reader shares DELETE.
// Windows comparison uses an empty per-run directory.
#include "api.h"
#include "../msipkg/report.h"
static D calls, context, value = 0xe3909aaa;
static D progress(Q a, Q b, Q c, Q d, D index, D why, Q from, Q to, void *data) {
    if (data == &value && a >= b && c >= d && index && why <= 1 && from != to)
        context++;
    calls++;
    return 0;
}
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static void status(int ok) {
    D e = ok ? 0 : GetLastError();
    field(!!ok);
    field(e);
}
static Q identify(Q f) {
    D info[13];
    CHECK(GetFileInformationByHandle(f, info), 1);
    return ((Q)info[11] << 32) | info[12];
}
void start(void) {
    static const W src[] = L"引渡.bin", dst[] = L"part.bin", done[] = L"done.bin";
    static const Q sa[] = {24, 0, 1};
    Create op = {sizeof op, 128, 0x08000000, 0, sa, 0};
    D n, data = 0;
    Q h = CreateFile2(src, 0xc0000000, 7, 1, &op);
    CHECK(h != BAD && WriteFile(h, &value, 4, &n, 0) && n == 4, 2);
    Q id = identify(h);
    D flags = 0;
    field(GetHandleInformation(h, &flags) && (flags & 1));
    field(GetFileAttributesW(src));
    status(CreateFile2(src, 0x80000000, 7, 1, 0) != BAD);
    CHECK(CloseHandle(h), 3);
    h = CreateFile2(src, 0x80000000, 1, 3, 0);
    CHECK(h != BAD, 4);
    status(MoveFileWithProgressW(src, dst, progress, &value, 2));
    CHECK(CloseHandle(h), 5);
    h = CreateFile2(src, 0x80000000, 7, 3, 0);
    CHECK(h != BAD, 6);
    status(MoveFileWithProgressW(src, dst, progress, &value, 2));
    field(identify(h) == id);
    field(ReadFile(h, &data, 4, &n, 0) && n == 4 && data == value);
    CHECK(CloseHandle(h), 7);
    field(GetFileAttributesW(src) == ~0u);
    op.attributes = 2 | 4;
    op.flags = op.qos = 0;
    op.security = 0;
    h = CreateFile2(done, 0x40000000, 7, 1, &op);
    CHECK(h != BAD && CloseHandle(h), 8);
    field(GetFileAttributesW(done));
    CHECK(SetFileAttributesW(done, 128), 9);
    status(MoveFileWithProgressA("part.bin", "done.bin", progress, &value, 0));
    status(MoveFileWithProgressA("part.bin", "done.bin", progress, &value, 1 | 2 | 8));
    h = CreateFile2(done, 0x80000000, 7, 3, 0);
    CHECK(h != BAD, 10);
    field(identify(h) == id);
    CHECK(CloseHandle(h), 11);
    status(MoveFileExW(done, src, 2 | 8));
    status(DeleteFileW(src));
    op.attributes = 1;
    h = CreateFile2(src, 0xc0000000, 7, 1, &op);
    CHECK(h != BAD && CloseHandle(h), 12);
    field(GetFileAttributesW(src));
    status(CreateFile2(src, 0x40000000, 7, 3, 0) != BAD);
    CHECK(SetFileAttributesW(src, 128) && DeleteFileW(src), 13);
    CHECK(CreateDirectoryW(L"one", 0), 14);
    h = CreateFile2(L"one\\child", 0x40000000, 7, 1, 0);
    CHECK(h != BAD && CloseHandle(h), 15);
    status(MoveFileWithProgressA("one", "two", progress, &value, 0));
    status(DeleteFileW(L"two\\child"));
    status(RemoveDirectoryW(L"two"));
    field(calls);
    field(context);
    finish(0);
}
