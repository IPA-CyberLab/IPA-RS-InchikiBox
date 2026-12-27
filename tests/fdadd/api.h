// All mutations are private to an initially empty test directory. Watch
// only this directory. Never inspect file paths supplied by the environment.
#include "../aqopen/api.h"
typedef unsigned short W;
API int CreateDirectoryW(const W *, H);
API int RemoveDirectoryW(const W *);
API int MoveFileExW(const W *, const W *, U);
API int SetFileAttributesW(const W *, U);
API int FlushFileBuffers(H);
API int ReadDirectoryChangesW(H, void *, U, int, U, U *, Overlap *, Complete);
enum { Files = 1, Dirs = 2, Attr = 4, Size = 8, WriteTime = 16 };
#define ROOT u"連絡"
#define A ROOT u"\\空"
#define B ROOT u"\\着信"
#define SUB ROOT u"\\配送"
#define DEEP SUB u"\\木曜"
#define OLD ROOT u"\\予定表"
#define OUTSIDE u"書類"
static U bytes[64], other[64];
static inline H dir(const W *path, U access) {
    H result = CreateFileW(path, access, 7, 0, 3, 0x42000000u, 0);
    CHECK(result != (H)~0ull, 51);
    return result;
}
static inline void start_watch(U access) {
    CHECK(CreateDirectoryW(ROOT, 0), 52);
    file = dir(ROOT, access);
    get.event = ev();
    issuer = GetCurrentThreadId();
}
static inline void open_watch(void) {
    start_watch(1);
}
static inline H create(const W *path) {
    H writer = CreateFileW(path, 0x40000000u, 7, 0, 1, 128, 0);
    CHECK(writer != (H)~0ull, 53);
    return writer;
}
static inline void add(const W *path) {
    drop(create(path));
}
static inline void erase(const W *path) {
    CHECK(DeleteFileW(path), 54);
}
static inline void move(const W *from, const W *to) {
    CHECK(MoveFileExW(from, to, 0), 55);
}
static inline void nest(void) {
    CHECK(CreateDirectoryW(SUB, 0), 56);
}
static inline void tidy(void) {
    CHECK(RemoveDirectoryW(SUB), 57);
}
static inline void close_watch(void) {
    if (get.event)
        drop(get.event);
    if (put.event)
        drop(put.event);
    if (file)
        drop(file);
    if (port)
        drop(port);
    CHECK(RemoveDirectoryW(ROOT), 58);
    finish();
}
static inline int watch(H h, void *buffer, U length, U filter, int tree, Overlap *ov, Complete fn) {
    SetLastError(0x3421);
    int ok = ReadDirectoryChangesW(h, buffer, length, tree, filter, 0, ov, fn);
    U err = GetLastError();
    note(ok);
    note(err);
    return ok;
}
static inline void listen_for(U filter, int tree) {
    CHECK(watch(file, bytes, sizeof bytes, filter, tree, &get, 0), 59);
}
// Record offsets, actions, byte lengths and name code units. Ignore the
// undocumented alignment bytes and never print a path or an OS handle.
static inline void records(const U *p, U n) {
    CHECK(n <= sizeof bytes, 60);
    while (n) {
        CHECK(n >= 12 && !(p[2] & 1) && p[2] <= n - 12, 61);
        note(p[0]);
        note(p[1]);
        note(p[2]);
        const W *text = (const W *)(p + 3);
        for (U j = 0; j < p[2] / 2; j++)
            note(text[j]);
        if (!p[0])
            return;
        CHECK(!(p[0] & 3) && p[0] >= 12 + p[2] && p[0] < n, 62);
        n -= p[0];
        p += p[0] / 4;
    }
}
static inline void seen(H h, Overlap *ov, const U *p) {
    U n = 0x2323;
    U wait = WaitForSingleObject(ov->event ? ov->event : h, 1300);
    note(wait);
    if (wait)
        return;
    SetLastError(0x8545);
    int ok = GetOverlappedResult(h, ov, &n, 0);
    outcome(ok);
    note(n);
    report(ov);
    if (ok)
        records(p, n);
}
static inline void inspect_changes(void) {
    seen(file, &get, bytes);
}
static inline void __attribute__((aligned(16))) complete_watch(U e, U n, Overlap *ov) {
    completed(e, n, ov);
    if (!e)
        records(bytes, n);
}
static inline void store_byte(H h) {
    U n = 0;
    CHECK(WriteFile(h, "z", 1, &n, 0) && n == 1 && FlushFileBuffers(h), 63);
}
