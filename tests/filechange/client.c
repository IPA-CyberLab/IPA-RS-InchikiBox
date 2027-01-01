// Run in an empty private directory. Compare the stream ID, data,
// creation and last-write times independently of the directory entry.
#include "api.h"
#include "../msipkg/report.h"
static const W draft[] = L"ib-draft.tmp", backup[] = L"ib-before.bak";
static Q ids[4];
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static Q stamp(D i) {
    return 132000000000000000ull + i * 20000000ull;
}
static Q pair(const D *d) {
    return d[0] | ((Q)d[1] << 32);
}
static Q identity(const D *d) {
    return d[12] | ((Q)d[11] << 32);
}
static void make(const W *name, D index) {
    Q h = CreateFileW(name, 0xc0000000, 7, 0, 1, 128, 0);
    D info[13], n;
    Q time = stamp(index);
    CHECK(h != ~0ull && WriteFile(h, &index, 4, &n, 0) && n == 4 &&
              SetFileTime(h, &time, 0, &time) && GetFileInformationByHandle(h, info),
          1);
    ids[index] = identity(info);
    CHECK(CloseHandle(h), 2);
}
static Q open_read(const W *name, D share) {
    return CreateFileW(name, 0x80000000, share, 0, 3, 128, 0);
}
static D describe(Q h) {
    D info[13], value = 0, n;
    CHECK(GetFileInformationByHandle(h, info) && ReadFile(h, &value, 4, &n, 0) && n == 4 &&
              value >= 1 && value <= 3 && CloseHandle(h),
          3);
    D id = 0, born = 0, written = 0;
    for (D i = 1; i <= 3; i++) {
        if (identity(info) == ids[i])
            id = i;
        if (pair(info + 1) == stamp(i))
            born = i;
        if (pair(info + 5) == stamp(i))
            written = i;
    }
    return value * 1000 + id * 100 + born * 10 + written;
}
static void record(const W *name) {
    Q h = open_read(name, 7);
    if (h == ~0ull) {
        field(GetLastError());
        return;
    }
    field(describe(h));
    CHECK(DeleteFileW(name), 4);
}
static void run(D i) {
    const W *target = i == 1 ? L"ib-report.txt" : L"新しい文書.txt";
    const W *keep = i == 2 || i == 6 ? 0 : backup;
    // Force compaction of the source when a previous backup is removed.
    ids[1] = ids[2] = ids[3] = 0;
    if (i == 1)
        make(backup, 3);
    if (i != 7)
        make(target, 1);
    if (i != 8)
        make(draft, 2);
    Q held = 0;
    if (i >= 3 && i <= 6) {
        held = open_read(i == 4 ? draft : target, i == 3 ? 1 : 7);
        CHECK(held != ~0ull, 5);
    }
    int ok = i == 1 ? ReplaceFileA("ib-report.txt", "ib-draft.tmp", "ib-before.bak", 0, 0, 0)
                    : ReplaceFileW(target, draft, keep, 0, 0, 0);
    field(ok ? 0 : GetLastError());
    field(held ? describe(held) : 0);
    record(target);
    record(draft);
    record(backup);
}
void start(void) {
    for (D i = 0; i < 9; i++)
        run(i);
    finish(0);
}
