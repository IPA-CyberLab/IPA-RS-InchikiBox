// Cover nested progress, cancellation, and stopping before and after
// transfer. The broker's 4 KiB pages must stay invisible to the caller.
#include "api.h"
static unsigned char input[Payload];
static const Q stamp = 133801632123456789ull;
typedef struct {
    D action, count, stop_at_start;
    Q source, target;
} Step;
static Step inner, outer;
static Q inspect(Q h, int check_stamp) {
    D info[13];
    CHECK(GetFileInformationByHandle(h, info), 11);
    if (check_stamp)
        CHECK((((Q)info[6] << 32) | info[5]) == stamp, 12);
    return ((Q)info[11] << 32) | info[12];
}
static D on_progress(Q bytes, Q copied, Q stream, Q position, D index, D why, Q from, Q to,
                     void *context) {
    Step *s = context;
    Q n = 0;
    CHECK((s == &inner || s == &outer) && bytes == Size && stream == Size && index == 1 &&
              copied == position && copied == (s->count ? Size : 0) && why == !s->count &&
              from != to,
          13);
    CHECK(GetFileSizeEx(from, &n) && n == Size && GetFileSizeEx(to, &n) && n == Size, 14);
    if (!s->count) {
        s->source = from;
        s->target = to;
    }
    CHECK(s->source == from && s->target == to && ++s->count <= 2, 15);
    if (s == &inner) {
        CHECK(outer.count == 2 && from != outer.source && to != outer.target, 16);
    } else if (s->stop_at_start) {
        CHECK(!copied, 19);
        return 2;
    } else if (copied == Size) {
        if (s->action)
            return s->action;
        CHECK(CopyFileExA("journal.bin", "nested.bin", on_progress, &inner, 0, 1), 17);
        CHECK(inner.count == 2 && GetFileSizeEx(to, &n) && n == Size, 18);
    }
    return 0;
}
void start(void) {
    Q in = GetStdHandle(-10);
    D n;
    for (D offset = 0; offset < Payload; offset += n)
        CHECK(ReadFile(in, input + offset, Payload - offset, &n, 0) && n && n <= Payload - offset,
              1);
    Q h = CreateFileW(L"journal.bin", 0xc0000000, 7, 0, 1, 128, 0);
    // Check the last copied byte, first untransferred byte, and the tail.
    static const unsigned char marker[] = {0x92, 0x57};
    CHECK(h != ~0ull && WriteFile(h, input, Payload, &n, 0) && n == Payload &&
              SetFilePointerEx(h, Prefix - 1, 0, 0) && WriteFile(h, marker, 2, &n, 0) && n == 2 &&
              SetFilePointerEx(h, Size - 1, 0, 0) && WriteFile(h, marker, 1, &n, 0) && n == 1 &&
              SetFileTime(h, 0, 0, &stamp) && CloseHandle(h),
          2);
    h = CreateFileW(L"控え.bin", 0xc0000000, 7, 0, 1, 128, 0);
    CHECK(h != ~0ull && WriteFile(h, input + 1, 13, &n, 0) && n == 13, 3);
    Q old = inspect(h, 0);
    CHECK(old && CloseHandle(h), 4);
    for (D action = 2; action; --action) {
        outer.action = action;
        outer.count = 0;
        CHECK(!CopyFileExW(L"journal.bin", action == 2 ? L"停止.bin" : L"削除.bin", on_progress,
                           &outer, 0, 1) &&
                  GetLastError() == 1235 && outer.count == 2,
              5);
    }
    outer = (Step){.stop_at_start = 1};
    CHECK(!CopyFileExW(L"journal.bin", L"開始.bin", on_progress, &outer, 0, 1) &&
              GetLastError() == 1235 && outer.count == 1,
          20);
    outer = (Step){0};
    CHECK(CopyFileExW(L"journal.bin", L"控え.bin", on_progress, &outer, 0, 0) && outer.count == 2,
          6);
    h = CreateFileW(L"控え.bin", 0x80000000, 7, 0, 3, 128, 0);
    CHECK(h != ~0ull && inspect(h, 1) == old && CloseHandle(h), 7);
    h = CreateFileW(L"nested.bin", 0x80000000, 7, 0, 3, 128, 0);
    CHECK(h != ~0ull && inspect(h, 1) != old && CloseHandle(h), 8);
    ExitProcess(0);
}
