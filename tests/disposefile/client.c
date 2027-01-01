// Record namespace and data lifetime independently. An existing reader
// must never start returning bytes belonging to a new file of the same name.
#include "../filehandoff/api.h"
#include "../msipkg/report.h"
typedef struct {
    D status, pad;
    Q length;
} Io;
API int DuplicateHandle(Q, Q, Q, Q *, D, int, D);
API int GetFileInformationByHandleEx(Q, D, void *, D);
API int SetFileInformationByHandle(Q, D, const void *, D);
API D NtSetInformationFile(Q, Io *, const void *, D, D);
static const W title[] = L"世代.bin";
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static Q identity(Q handle) {
    D info[13];
    CHECK(GetFileInformationByHandle(handle, info), 1);
    return ((Q)info[11] << 32) | info[12];
}
static D remove_flag(Q f, D flags, int native, D size) {
    Io io;
    if (native)
        return NtSetInformationFile(f, &io, &flags, size, 64);
    int ok = SetFileInformationByHandle(f, 21, &flags, size);
    return ok ? 0 : GetLastError();
}
static Q create(D value) {
    Q f = CreateFileW(title, 0xc0010000, 7, 0, 1, 128, 0);
    if (f != BAD) {
        D n;
        CHECK(WriteFile(f, &value, 4, &n, 0) && n == 4, 2);
    }
    return f;
}
static void probe(void) {
    Q f = CreateFileW(title, 0x80000000, 7, 0, 3, 128, 0);
    field(f == BAD ? GetLastError() : 0);
    CHECK(f == BAD || CloseHandle(f), 3);
}
static void pending(Q f) {
    unsigned char data[24];
    CHECK(GetFileInformationByHandleEx(f, 1, data, sizeof data), 4);
    field(data[20]);
}
static void clean(void) {
    if (GetFileAttributesW(title) != ~0u)
        CHECK(SetFileAttributesW(title, 128) && DeleteFileW(title), 5);
}
static void generation(int native, D flags) {
    Q first = create(0x67481234), duplicate = 0;
    CHECK(first != BAD && DuplicateHandle(BAD, first, BAD, &duplicate, 0, 0, 2), 6);
    Q old = CreateFileW(title, 0x80000000, 7, 0, 3, 128, 0);
    CHECK(old != BAD, 7);
    Q original_id = identity(old);
    field(remove_flag(first, flags, native, 4));
    pending(old);
    probe();
    CHECK(CloseHandle(first), 8);
    probe();
    CHECK(CloseHandle(duplicate), 9);
    pending(old);
    probe();
    Q second = create(0xdeb51aba);
    field(second == BAD ? GetLastError() : 0);
    field(second != BAD && identity(second) != original_id);
    D n = 0, x = 0;
    field(identity(old) == original_id && ReadFile(old, &x, 4, &n, 0) && n == 4 && x == 0x67481234);
    CHECK(CloseHandle(old), 10);
    probe();
    if (second != BAD)
        CHECK(CloseHandle(second), 11);
    clean();
}
static void guards(int native) {
    Q f = create(7);
    CHECK(f != BAD, 12);
    Q r = CreateFileW(title, 0x80000000, 7, 0, 3, 128, 0);
    CHECK(r != BAD, 13);
    field(remove_flag(r, 1, native, 4));
    field(remove_flag(f, 1, native, 3));
    field(remove_flag(f, 1, native, 4));
    pending(r);
    field(remove_flag(f, 0, native, 4));
    pending(r);
    CHECK(CloseHandle(r) && CloseHandle(f), 14);
    probe();
    clean();
    f = create(9);
    CHECK(f != BAD && SetFileAttributesW(title, 1), 15);
    field(remove_flag(f, 1, native, 4));
    field(remove_flag(f, 17, native, 4));
    CHECK(CloseHandle(f), 16);
    probe();
    clean();
}
void start(void) {
    for (int i = 0; i < 2; i++) {
        generation(i, 1);
        generation(i, 3);
        guards(i);
    }
    finish(0);
}
