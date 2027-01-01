// Record what each system actually notifies. The size and count of
// chunks are not fixed across Windows filesystems.
#include "../copyflow/api.h"
#include "../msipkg/report.h"
typedef struct {
    D type, pad, index, flags;
    Q source, target, detail[6];
} Notice;
typedef struct {
    D size, flags;
    D *cancel;
    D (*report)(const Notice *, void *);
    void *context;
} Options;
_Static_assert(sizeof(Notice) == 80 && sizeof(Options) == 32, "Windows 64-bit ABI");
API D CopyFile2(const W *, const W *, const Options *);
enum { Size = 8193 };
static unsigned char bytes[Size], other[Size];
static D good, mode, started, finished, chunks, sends, cancel, stopped;
static Q previous, announced, src, dest;
static D report(const Notice *m, void *arg) {
    if (arg != &mode || !m)
        return 1;
    if (m->type == 5)
        return 0;
    if (m->type < 1 || m->type > 4) {
        good = 0;
        return 0;
    }
    Q n;
    if (m->index != 1 || !GetFileSizeEx(m->source, &n) || n != Size ||
        !GetFileSizeEx(m->target, &n) || m->source == m->target)
        good = 0;
    const Q *v = m->detail;
    if (m->type == 3) {
        if (started++ || v[0] != Size || v[1] != Size)
            good = 0;
        src = m->source;
        dest = m->target;
        if (mode == 3)
            return 3;
    }
    if (!started || m->source != src || m->target != dest || finished)
        good = 0;
    if (m->type == 1) {
        if (v[0] != sends++ || !v[1] || v[1] > Size - previous || v[2] != Size || v[3] != Size)
            good = 0;
        announced = v[1];
    }
    if (m->type == 2) {
        if (v[0] != chunks++ || v[1] != announced || v[2] != Size || v[3] != previous + announced ||
            v[4] != Size || v[5] != v[3])
            good = 0;
        previous = v[3];
        if ((mode == 1 || mode == 2) && !stopped++)
            return mode;
        if (mode == 4)
            cancel = 1;
    }
    if (m->type == 4) {
        if (v[0] != Size || v[1] != previous || v[2] != Size || v[3] != previous)
            good = 0;
        finished++;
    }
    return 0;
}
static void field(D value) {
    if (pos)
        append(",");
    number(value);
}
static void trial(D test) {
    mode = test;
    started = finished = chunks = sends = stopped = 0;
    previous = announced = 0;
    good = 1;
    cancel = test == 5;
    Options o = {test == 8 ? 16 : sizeof o, test == 6, &cancel, report, &mode};
    if (test == 6) {
        Q f = CreateFileW(L"to.bin", 0x40000000, 7, 0, 1, 128, 0);
        CHECK(f != ~0ull && CloseHandle(f), 2);
    }
    D result = CopyFile2(test == 7 ? L"missing.bin" : L"from.bin", L"to.bin", test == 9 ? 0 : &o);
    Q h = CreateFileW(L"to.bin", 0x80000000, 7, 0, 3, 128, 0);
    D present = h != ~0ull, done = 0, exact = 1;
    if (present) {
        Q size;
        CHECK(GetFileSizeEx(h, &size) && size <= Size, 3);
        CHECK(ReadFile(h, other, Size, &done, 0) && done == size && CloseHandle(h), 4);
        for (D i = 0; i < done; i++)
            if (bytes[i] != other[i])
                exact = 0;
        CHECK(DeleteFileW(L"to.bin"), 5);
    } else
        CHECK(GetLastError() == 2, 6);
    field(result);
    field(good);
    field(started);
    field(!!sends);
    field(!!chunks);
    field(finished);
    field(previous == Size);
    field(present);
    field(done == Size ? 2 : !!done);
    field(exact);
}
void start(void) {
    for (D i = 0; i < Size; i++)
        bytes[i] = (i * 19 + 57) ^ (i >> 8);
    Q h = CreateFileW(L"from.bin", 0x40000000, 7, 0, 1, 128, 0);
    D n;
    CHECK(h != ~0ull && WriteFile(h, bytes, Size, &n, 0) && n == Size && CloseHandle(h), 1);
    for (D i = 0; i < 10; i++)
        trial(i);
    CHECK(DeleteFileW(L"from.bin"), 7);
    finish(0);
}
