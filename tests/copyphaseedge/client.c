// Distinguish an empty, successfully opened stream from an unavailable
// source even when the destination would also reject the copy.
#include "../copyphases/layout.h"
static D count, phase, stream, status, length, total, unchanged;
static const W target[] = L"保管.dat", source[] = L"原稿.dat";
static D progress(const Notice *p, void *context) {
    CHECK(p && context == &count, 1);
    ++count;
    if (p->type == 6) {
        phase = p->error.phase;
        stream = p->error.stream;
        status = p->error.hr;
        length = p->error.stream_size;
        total = p->error.total;
        unchanged = !p->error.chunk && !p->error.stream_done && !p->error.copied;
    }
    return 0;
}
static Q write_new(const W *name, D size) {
    static const unsigned char data[1021] = {0x71};
    D written;
    Q f = CreateFileW(name, 0x40000000, 0, 0, 1, 128, 0);
    CHECK(f != ~0ull, 2);
    if (size)
        CHECK(WriteFile(f, data, size, &written, 0) && written == size, 3);
    return f;
}
static void check(D size, int busy) {
    Q held = write_new(source, size);
    if (!busy)
        CHECK(CloseHandle(held), 4);
    Params p = {sizeof p, 1, 0, progress, &count};
    phase = stream = status = length = total = count = unchanged = 0;
    field(CopyFile2(source, target, &p));
    field(count);
    field(phase);
    field(stream);
    field(status);
    field(length);
    field(total);
    field(unchanged);
    if (busy)
        CHECK(CloseHandle(held), 5);
    CHECK(DeleteFileW(source), 6);
    Q f = CreateFileW(target, 0x80000000, 7, 0, 3, 128, 0);
    D n;
    unsigned char bytes[3];
    CHECK(f != ~0ull && ReadFile(f, bytes, 3, &n, 0) && n == 2 && bytes[0] == 0x71 && !bytes[1] &&
              CloseHandle(f),
          7);
}
void start(void) {
    CHECK(CloseHandle(write_new(target, 2)), 8);
    check(0, 0);
    check(1, 0);
    check(17, 0);
    check(1021, 0);
    check(1021, 1);
    CHECK(DeleteFileW(target), 9);
    finish(0);
}
