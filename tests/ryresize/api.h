// New file in an empty private directory. Follow a single stream across
// growth, truncation, close/reopen and rename without querying host paths.
#include "../fyshort/api.h"
API int SetEndOfFile(H);
static inline void sample_stream(H h) {
    Q meta[3];
    CHECK(GetFileInformationByHandleEx(h, 1, meta, sizeof meta), 77);
    note((U)meta[0]);
    note((U)meta[1]);
}
static inline H writable(const W *name, U disposition) {
    H h = CreateFileW(name, 0xc0000000u, 7, 0, disposition, 128, 0);
    CHECK(h != Invalid, 76);
    return h;
}
static inline void write_length(H h, U length) {
    U n;
    CHECK(length <= sizeof payload && WriteFile(h, payload, length, &n, 0) && n == length, 78);
}
static inline void sizes(const W *name, const U *lengths, U count, int reopen) {
    CHECK(CreateDirectoryW(ROOT, 0), 71);
    H h = writable(name, 1);
    sample_stream(h);
    for (U i = 0; i < count; i++) {
        if (!i)
            write_length(h, lengths[i]);
        else
            CHECK(SetFilePointerEx(h, lengths[i], 0, 0) && SetEndOfFile(h), 79);
        sample_stream(h);
        CHECK(FlushFileBuffers(h), 80);
        if (reopen) {
            drop(h);
            h = writable(name, 3);
        }
        sample_stream(h);
    }
    drop(h);
    erase(name);
    close_watch();
}
static inline void rename_stream(const W *name, const W *other, U length) {
    CHECK(CreateDirectoryW(ROOT, 0), 71);
    H h = writable(name, 1);
    write_length(h, length);
    CHECK(FlushFileBuffers(h), 80);
    sample_stream(h);
    drop(h);
    for (U i = 0; i < 2; i++) {
        const W *to = i ? name : other;
        move(i ? other : name, to);
        h = writable(to, 3);
        sample_stream(h);
        write_length(h, 1);
        sample_stream(h);
        drop(h);
    }
    erase(name);
    close_watch();
}
