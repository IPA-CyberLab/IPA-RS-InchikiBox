// Observe preallocation, stream notifications, termination and byte
// contents on the two APIs without assuming a particular chunk count.
#include "../copyphases/layout.h"
enum { Size = 4111 };
static unsigned char original[Size], actual[Size];
static D trace, calls, attempt, cancel, first_length, last_done;
static D observe(D event, Q target, Q position) {
    if (calls < 8)
        trace = trace * 10 + event;
    if (!calls) {
        Q size = 0;
        first_length = GetFileSizeEx(target, &size) ? (D)size : ~0u;
    }
    calls++;
    last_done = position;
    if (attempt == 1 && event == 3)
        return 2;
    if (attempt == 2 && event == 2)
        return 2;
    return 0;
}
static D report(const Notice *p, void *data) {
    CHECK(data == &attempt && p, 1);
    if (p->type > 4 || !p->type)
        return 0;
    return observe(p->type, p->progress.to,
                   p->type == 2   ? p->progress.values[5]
                   : p->type == 4 ? p->progress.values[3]
                                  : last_done);
}
static D progress(Q total, Q done, Q stream, Q offset, D index, D kind, Q from, Q to, void *data) {
    CHECK(total == Size && stream == total && done == offset && data == &attempt && index == 1 &&
              from != to,
          2);
    return observe(kind ? 3 : 2, to, done);
}
static void sample(D modern, D mode) {
    trace = calls = first_length = last_done = 0;
    attempt = mode;
    cancel = mode == 3;
    Params p = {sizeof p, 1, &cancel, report, &attempt};
    D result;
    if (modern)
        result = CopyFile2(L"source.dat", L"target.dat", &p);
    else
        result = CopyFileExW(L"source.dat", L"target.dat", progress, &attempt, &cancel, 1)
                     ? 0
                     : GetLastError();
    Q h = CreateFileW(L"target.dat", 0x80000000, 7, 0, 3, 128, 0);
    D n = 0, nonzero = 0, same = 0;
    if (h != ~0ull) {
        CHECK(ReadFile(h, actual, Size, &n, 0) && n <= Size && CloseHandle(h), 3);
        for (D i = 0; i < n; i++) {
            nonzero += (actual[i] != 0);
            same += (actual[i] == original[i]);
        }
        CHECK(DeleteFileW(L"target.dat"), 4);
    } else
        CHECK(GetLastError() == 2, 5);
    field(result);
    field(trace);
    field(calls);
    field(first_length);
    field(last_done);
    field(h != ~0ull);
    field(n);
    field(nonzero);
    field(same);
}
void start(void) {
    for (D i = 0; i < Size; i++)
        original[i] = 1 + i % 251;
    Q f = CreateFileW(L"source.dat", 0x40000000, 7, 0, 1, 128, 0);
    D n;
    CHECK(f != ~0ull && WriteFile(f, original, Size, &n, 0) && n == Size && CloseHandle(f), 6);
    for (D m = 0; m < 2; m++)
        for (D i = 0; i < 4; i++)
            sample(m, i);
    CHECK(DeleteFileW(L"source.dat"), 7);
    finish(0);
}
