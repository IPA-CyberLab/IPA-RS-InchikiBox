// Capture the error union independently of the CopyFile2 return value.
#include "layout.h"
static D calls, trace, stage, stream, status, chunk, length, position, total, copied;
static D on_error(const Notice *p, void *ctx) {
    CHECK(p && ctx == &calls, 1);
    trace = 10 * trace + p->type;
    if (p->type == 6) {
        ++calls;
        stage = p->error.phase;
        stream = p->error.stream;
        status = p->error.hr;
        chunk = p->error.chunk;
        length = p->error.stream_size;
        position = p->error.stream_done;
        total = p->error.total;
        copied = p->error.copied;
    }
    return 0;
}
static void make(const W *name, D flags) {
    Q file = CreateFileW(name, 0x40000000, 7, 0, 1, flags, 0);
    D n;
    CHECK(file != ~0ull && WriteFile(file, "123456789", 9, &n, 0) && n == 9 && CloseHandle(file),
          2);
}
static void test(const W *src, const W *dst, D flags) {
    Params p = {sizeof p, flags, 0, on_error, &calls};
    calls = trace = stage = stream = status = chunk = length = position = total = copied = 0;
    D hr = CopyFile2(src, dst, &p);
    field(hr);
    field(calls);
    field(trace);
    field(stage);
    field(stream);
    field(status);
    field(chunk);
    field(length);
    field(position);
    field(total);
    field(copied);
}
void start(void) {
    make(L"in.bin", 128);
    make(L"taken.bin", 128);
    make(L"locked.bin", 1);
    test(L"none.bin", L"new.bin", 0);
    test(L"in.bin", L"taken.bin", 1);
    test(L"in.bin", L"locked.bin", 0);
    Q h = CreateFileW(L"in.bin", 0x80000000, 0, 0, 3, 128, 0);
    CHECK(h != ~0ull, 3);
    test(L"in.bin", L"new.bin", 0);
    CHECK(CloseHandle(h), 4);
    CHECK(SetFileAttributesW(L"locked.bin", 128) && DeleteFileW(L"locked.bin") &&
              DeleteFileW(L"taken.bin") && DeleteFileW(L"in.bin"),
          5);
    finish(0);
}
