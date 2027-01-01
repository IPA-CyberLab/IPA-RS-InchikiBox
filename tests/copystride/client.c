// Record the reference filesystem's actual choice of transfer size.
// No assumed progress granularity and no dependency on a host file.
#include "../copyphases/layout.h"
API int SetFilePointerEx(Q, Q, Q *, D);
static D stopped, steps, first, latest, initial, starts;
static D record(Q target, Q done, int begin) {
    if (begin) {
        Q length;
        starts++;
        initial = GetFileSizeEx(target, &length) ? (D)length : ~0u;
    } else {
        if (!steps++)
            first = done;
        latest = done;
        if (stopped)
            return 2;
    }
    return 0;
}
static D legacy(Q total, Q done, Q stream, Q copied, D index, D why, Q src, Q to, void *data) {
    CHECK(total == stream && done == copied && index == 1 && src != to && data == &steps, 1);
    return record(to, done, why == 1);
}
static D modern(const Notice *event, void *data) {
    CHECK(event && data == &steps, 2);
    if (event->type != 2 && event->type != 3)
        return 0;
    return record(event->progress.to, event->type == 2 ? event->progress.values[5] : 0,
                  event->type == 3);
}
static void sample(D size, int second, D stop) {
    const W *source = L"原稿.bin", *target = L"控え.bin";
    Q h = CreateFileW(source, 0x40000000, 7, 0, 1, 128, 0);
    CHECK(h != ~0ull, 3);
    D n;
    if (size)
        CHECK(SetFilePointerEx(h, size - 1, 0, 0) && WriteFile(h, "*", 1, &n, 0) && n == 1, 4);
    CHECK(CloseHandle(h), 5);
    stopped = stop;
    steps = first = latest = initial = starts = 0;
    Params p = {sizeof p, 1, 0, modern, &steps};
    D rc = second                                              ? CopyFile2(source, target, &p)
           : CopyFileExW(source, target, legacy, &steps, 0, 1) ? 0
                                                               : GetLastError();
    field(rc);
    field(starts ? initial : ~0u);
    field(steps);
    field(first);
    field(latest);
    h = CreateFileW(target, 0x80000000, 7, 0, 3, 128, 0);
    if (h != ~0ull) {
        Q length;
        unsigned char byte = 0;
        CHECK(GetFileSizeEx(h, &length), 6);
        if (length) {
            CHECK(SetFilePointerEx(h, length - 1, 0, 0) && ReadFile(h, &byte, 1, &n, 0) && n == 1,
                  7);
        }
        field(length + (byte == '*' ? 1000000u : 0));
        CHECK(CloseHandle(h) && DeleteFileW(target), 8);
    } else {
        CHECK(GetLastError() == 2, 9);
        field(~0u);
    }
    CHECK(DeleteFileW(source), 10);
}
void start(void) {
    for (int i = 0; i < 2; ++i) {
        sample(0, i, 0);
        sample(65536, i, 0);
        sample(65537, i, 0);
        sample(131073, i, 0);
        sample(131073, i, 1);
        sample(400001, i, 1);
    }
    finish(0);
}
