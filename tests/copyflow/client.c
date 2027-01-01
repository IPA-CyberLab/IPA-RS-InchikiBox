// All paths are relative to an empty private directory. Compare progress
// and cleanup separately, without assuming the reference OS chunk size.
#include "api.h"
#include "../msipkg/report.h"
#ifndef COPY_BYTES
#define COPY_BYTES 12289
#endif
enum { Size = COPY_BYTES };
static unsigned char source[Size], copy[Size];
static D mode, calls, cancel, ok, switched, handles;
static Q last;
static D progress(Q total, Q count, Q stream, Q done, D index, D reason, Q from, Q to, void *data) {
    Q n = 0;
    if (data != &calls || total != Size || stream != total || count != done || done > total ||
        count < last || index != 1 || reason > 1)
        ok = 0;
    if (!calls && reason == 1 && !done)
        switched = 1;
    if (from == to || !GetFileSizeEx(from, &n) || n != total || !GetFileSizeEx(to, &n))
        handles = 0;
    calls++;
    last = count;
    if (mode == 1 || mode == 2 || mode == 3)
        return mode;
    if (mode == 4)
        cancel = 1;
    return 0;
}
static void field(D value) {
    if (pos)
        append(",");
    number(value);
}
static void trial(D which) {
    mode = which;
    cancel = which == 5;
    calls = last = switched = 0;
    ok = handles = 1;
    if (which == 6) {
        Q f = CreateFileW(L"copy-to.bin", 0x40000000, 7, 0, 1, 128, 0);
        CHECK(f != ~0ull && CloseHandle(f), 2);
    }
    int result = which & 1
                     ? CopyFileExA("copy-from.bin", "copy-to.bin", progress, &calls, &cancel, 0)
                     : CopyFileExW(L"copy-from.bin", L"copy-to.bin", which == 7 ? 0 : progress,
                                   &calls, &cancel, which == 6);
    D error = result ? 0 : GetLastError();
    Q h = CreateFileW(L"copy-to.bin", 0x80000000, 7, 0, 3, 128, 0);
    D present = h != ~0ull, n = 0, exact = 1;
    if (present) {
        Q size;
        CHECK(GetFileSizeEx(h, &size) && size <= Size, 3);
        CHECK(ReadFile(h, copy, Size, &n, 0) && n == size && CloseHandle(h), 4);
        for (D i = 0; i < n; i++)
            if (copy[i] != source[i])
                exact = 0;
        CHECK(DeleteFileW(L"copy-to.bin"), 5);
    } else
        CHECK(GetLastError() == 2, 6);
    field(!!result);
    field(error);
    field(calls > 1 ? 2 : calls);
    field(switched);
    field(ok);
    field(handles);
    field(last == Size);
    field(present);
    field(n == Size ? 2 : !!n);
    field(exact);
}
void start(void) {
    for (D i = 0; i < Size; i++)
        source[i] = (i * 73 + 41) ^ (i >> 9);
    Q h = CreateFileW(L"copy-from.bin", 0x40000000, 7, 0, 1, 128, 0);
    D n;
    CHECK(h != ~0ull && WriteFile(h, source, Size, &n, 0) && n == Size && CloseHandle(h), 1);
    for (D i = 0; i < 8; i++)
        trial(i);
    CHECK(DeleteFileW(L"copy-from.bin"), 7);
    finish(0);
}
