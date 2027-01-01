// Keep a reader alive over a replacement. Compare both name lookup and
// handle identity; they need not select the same generation.
#include "request.h"
#include "../msipkg/report.h"
static const W source[] = L"追記.bin", dest[] = L"記録.bin";
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static Q make(const W *path, D value) {
    Q h = CreateFileW(path, 0xc0010000, 7, 0, 1, 128, 0);
    D n;
    CHECK(h != BAD && WriteFile(h, &value, 4, &n, 0) && n == 4, 1);
    return h;
}
static Q view(const W *path) {
    Q h = CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0);
    CHECK(h != BAD, 2);
    return h;
}
static D word(Q h) {
    D n, data;
    CHECK(ReadFile(h, &data, 4, &n, 0) && n == 4, 3);
    return data;
}
static void cleanup(const W *name) {
    if (GetFileAttributesW(name) != ~0u)
        CHECK(SetFileAttributesW(name, 128) && DeleteFileW(name), 4);
}
static void test(int native, D mode) {
    Q f = make(dest, 0x8745), old = identity(f);
    CHECK(CloseHandle(f), 5);
    if (mode >= 3)
        CHECK(SetFileAttributesW(dest, 1), 6);
    Q reader = mode < 3 ? view(dest) : BAD;
    Q writer = make(source, 0xd1f2), fresh = identity(writer);
    static const D options[] = {0, 1, 3, 1, 65};
    D rc = rename_to(writer, native, dest, options[mode]);
    field(rc);
    field(old != fresh);
    field(identity(writer) == fresh);
    field(GetFileAttributesW(source) == ~0u);
    field(reader != BAD && identity(reader) == old);
    field(reader != BAD && word(reader) == 0x8745);
    Q next = view(dest);
    field(identity(next) == fresh);
    field(identity(next) == old);
    field(word(next) == 0xd1f2);
    field(GetFileAttributesW(dest) & 1);
    CHECK(CloseHandle(next) && CloseHandle(writer), 7);
    if (reader != BAD)
        CHECK(CloseHandle(reader), 8);
    cleanup(source);
    cleanup(dest);
}
void start(void) {
    for (int native = 0; native < 2; native++)
        for (D mode = 0; mode < 5; mode++)
            test(native, mode);
    finish(0);
}
