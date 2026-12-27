// Keep observations portable. Compare object and parent IDs with separate
// file opens, and record the presence of times instead of their actual values.
#include "../fnbasic/api.h"
API int ReadDirectoryChangesExW(H, void *, U, int, U, U *, Overlap *, Complete, U);
API int GetFileInformationByHandle(H, void *);
static Q expected, parent;
static inline Q file_id(H f) {
    U data[13];
    CHECK(GetFileInformationByHandle(f, data), 81);
    return ((Q)data[11] << 32) | data[12];
}
static inline Q identity(const W *name) {
    H f = dir(name, 128);
    Q result = file_id(f);
    drop(f);
    return result;
}
static inline int extended(H d, U limit, U filter, int tree, U format, Complete routine) {
    parent = file_id(d);
    SetLastError(0x3421);
    int ok = ReadDirectoryChangesExW(d, bytes, limit, tree, filter, 0, &get, routine, format);
    result_change(ok);
    return ok;
}
static inline Q read_pair(const U *p) {
    return ((Q)p[1] << 32) | p[0];
}
// A packed stream can contain several records at DWORD offsets even on
// ARM64. Decode 64-bit fields from two words. Never read alignment bytes.
static inline void changes_ex(const U *p, U n) {
    CHECK(n <= sizeof bytes, 82);
    while (n) {
        CHECK(n >= 84, 83);
        U length = p[20] & 65535;
        CHECK(!(length & 1) && length <= n - 84, 84);
        note(p[0]);
        note(p[1]);
        note(!!read_pair(p + 2) | (!!read_pair(p + 4) << 1) | (!!read_pair(p + 6) << 2) |
             (!!read_pair(p + 8) << 3));
        wide(read_pair(p + 10));
        wide(read_pair(p + 12));
        note(p[14]);
        note(p[15]);
        Q id = read_pair(p + 16), root = read_pair(p + 18);
        note(!id ? 0 : id == expected ? 1 : 2);
        note(!root ? 0 : root == parent ? 1 : 2);
        note(p[20] >> 16);
        note(length);
        const W *text = (const W *)(p + 21);
        for (U j = 0; j < length / 2; j++)
            note(text[j]);
        if (!p[0])
            return;
        CHECK(!(p[0] & 3) && p[0] >= 84 + length && p[0] < n, 85);
        n -= p[0];
        p += p[0] / 4;
    }
}
static inline void inspect_ex(H d) {
    U wait = WaitForSingleObject(get.event, 600);
    note(wait);
    if (wait) {
        outcome(CancelIoEx(d, &get));
        note(WaitForSingleObject(get.event, 600));
    }
    U n = 0x2323;
    SetLastError(0x8545);
    int ok = GetOverlappedResult(d, &get, &n, 0);
    outcome(ok);
    note(n);
    report(&get);
    if (ok)
        changes_ex(bytes, n);
}
static inline void __attribute__((aligned(16))) complete_ex(U e, U n, Overlap *ov) {
    completed(e, n, ov);
    if (!e)
        changes_ex(bytes, n);
}
static inline void add_watch(U limit, U format, const W *name) {
    open_watch();
    if (extended(file, limit, Files, 0, format, 0)) {
        add(name);
        expected = identity(name);
        if (format == 1)
            inspect_changes();
        else
            inspect_ex(file);
        erase(name);
    } else
        report(&get);
    close_watch();
}
