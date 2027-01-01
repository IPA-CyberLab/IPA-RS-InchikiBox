// A duplicated handle and a second open have distinct lifetimes.
// Keep all names inside the dedicated working directory.
#include "../filehandoff/api.h"
#include "../msipkg/report.h"
API Q CreateFileA(const char *, D, D, Q, D, D, Q);
API int DuplicateHandle(Q, Q, Q, Q *, D, int, D);
API int GetFileInformationByHandleEx(Q, D, void *, D);
API int SetFileInformationByHandle(Q, D, const void *, D);
static const W path[] = L"auto.bin";
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static void probe(D share) {
    Q h = CreateFileW(path, 0x80000000, share, 0, 3, 128, 0);
    D code = h == BAD ? GetLastError() : 0;
    field(code);
    CHECK(h == BAD || CloseHandle(h), 1);
}
static D pending(Q h) {
    unsigned char info[24];
    CHECK(GetFileInformationByHandleEx(h, 1, info, sizeof info), 2);
    return info[20];
}
static Q temp(D mode, D disposition) {
    if (!mode)
        return CreateFileW(path, 0xc0000000, 7, 0, disposition, 0x04000080, 0);
    if (mode == 1)
        return CreateFileA("auto.bin", 0xc0000000, 7, 0, disposition, 0x04000080, 0);
    Create o = {sizeof o, 128, 0x04000000, 0, 0, 0};
    return CreateFile2(path, 0xc0000000, 7, disposition, &o);
}
static void trial(D mode) {
    Q lock = CreateFileW(path, 0x80000000, 3, 0, 1, 128, 0);
    CHECK(lock != BAD, 3);
    Q hit = temp(mode, 3);
    field(hit == BAD ? GetLastError() : 0);
    CHECK(hit == BAD && CloseHandle(lock), 4);
    Q owner = temp(mode, 3), dup = 0;
    D value = 0x80389d12u + mode, got = 0, n;
    CHECK(owner != BAD && WriteFile(owner, &value, 4, &n, 0) && n == 4, 5);
    field(pending(owner));
    probe(3);
    CHECK(DuplicateHandle(BAD, owner, BAD, &dup, 0, 0, 2), 6);
    Q other = CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0);
    CHECK(other != BAD && CloseHandle(owner), 7);
    probe(7);
    unsigned char clear = 0;
    int ok = SetFileInformationByHandle(dup, 4, &clear, 1);
    field(ok ? 0 : GetLastError());
    field(pending(other));
    CHECK(CloseHandle(dup), 8);
    field(pending(other));
    probe(7);
    field(ReadFile(other, &got, 4, &n, 0) && n == 4 && got == value);
    CHECK(CloseHandle(other), 9);
    probe(7);
    if (GetFileAttributesW(path) != ~0u)
        CHECK(DeleteFileW(path), 10);
    Q h = temp(mode, 1);
    CHECK(h != BAD && CloseHandle(h), 11);
    probe(7);
}
void start(void) {
    for (D mode = 0; mode < 3; mode++)
        trial(mode);
    finish(0);
}
