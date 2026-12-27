#include "../fxadd/api.h"
API int GetFileInformationByHandleEx(H, U, void *, U);
static unsigned char payload[8200];
static inline void measure_sizes(const W *name, const U *sizes, U count) {
    CHECK(CreateDirectoryW(ROOT, 0), 71);
    get.event = ev();
    for (U i = 0; i < count; i++) {
        H dst = CreateFileW(name, 0xc0000000u, 7, 0, 1, 128, 0);
        CHECK(dst != Invalid, 72);
        H d = dir(ROOT, 1);
        CHECK(ReadDirectoryChangesExW(d, bytes, sizeof bytes, 0, Size, 0, &get, 0, 2), 73);
        U count = 0;
        CHECK(sizes[i] <= sizeof payload && WriteFile(dst, payload, sizes[i], &count, 0) &&
                  count == sizes[i] && FlushFileBuffers(dst),
              74);
        CHECK(!WaitForSingleObject(get.event, 900) && GetOverlappedResult(d, &get, &count, 0) &&
                  count >= 84,
              75);
        Q meta[3];
        CHECK(GetFileInformationByHandleEx(dst, 1, meta, sizeof meta), 76);
        note(sizes[i]);
        note(bytes[10]);
        note(bytes[12]);
        note((U)meta[0]);
        note((U)meta[1]);
        drop(d);
        drop(dst);
        erase(name);
    }
    close_watch();
}
static inline void switch_type(U first_class, U next_class) {
    open_watch();
    CHECK(extended(file, sizeof bytes, Files, 0, first_class, 0), 88);
    add(A);
    expected = identity(A);
    if (first_class == 1)
        inspect_changes();
    else
        inspect_ex(file);
    if (extended(file, sizeof bytes, Files, 0, next_class, 0)) {
        add(B);
        expected = identity(B);
        U wait = WaitForSingleObject(get.event, 600);
        note(wait);
        if (wait)
            outcome(CancelIoEx(file, &get));
        U n = 0;
        SetLastError(0x8545);
        int ok = GetOverlappedResult(file, &get, &n, 0);
        outcome(ok);
        note(n);
        report(&get);
        if (ok && n) {
            if (n < 84)
                records(bytes, n);
            else
                changes_ex(bytes, n);
        }
        erase(B);
    } else
        report(&get);
    erase(A);
    close_watch();
}
