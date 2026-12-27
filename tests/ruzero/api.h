// Compare allocation reported by FILE_STANDARD_INFO on two independent
// handles. Recreate the file for every row, including the zero-EOF path.
#include "../ryresize/api.h"
enum { Keep, Flush, Reopen, FreshWriter, EmptyAgain, SetLength, Reset, Cut, Tail, Seek };
static inline void extent(H h, U length) {
    CHECK(SetFilePointerEx(h, length, 0, 0) && SetEndOfFile(h), 82);
}
static inline void rewrite(U initial, U retained, U how) {
    static const U lengths[] = {1, 624, 4095, 4096, 4097, 8192, 8193};
    const W *path = ROOT u"\\明日";
    CHECK(CreateDirectoryW(ROOT, 0), 83);
    // Six size pairs per iteration. Reserve the last word for the count.
    // Cap large initial writes to stay within the same session IPC quota.
    U rows = initial > 4096 ? 5 : 7;
    _Static_assert(sizeof lengths / sizeof lengths[0] == 7 && 7 * 12 <= 95, "record capacity");
    for (U i = 0; i < rows; i++) {
        H h = writable(path, 1);
        if (initial)
            write_length(h, initial);
        if (how == Flush)
            CHECK(FlushFileBuffers(h), 84);
        if (how == Reopen || how == Reset || how == Cut) {
            drop(h);
            h = writable(path, how == Reset ? 2 : how == Cut ? 5 : 3);
        }
        if (how != Reset && how != Cut && how != Tail && how != Seek)
            extent(h, retained);
        if (how == EmptyAgain)
            extent(h, retained);
        if (how == FreshWriter) {
            drop(h);
            h = writable(path, 3);
        }
        U offset = how == Tail ? initial : retained;
        CHECK(SetFilePointerEx(h, offset, 0, 0), 85);
        if (how == SetLength)
            extent(h, offset + lengths[i]);
        else
            write_length(h, lengths[i]);
        sample_stream(h);
        CHECK(FlushFileBuffers(h), 86);
        sample_stream(h);
        H peer = writable(path, 3);
        sample_stream(peer);
        sample_stream(h);
        drop(h);
        sample_stream(peer);
        drop(peer);
        h = writable(path, 3);
        sample_stream(h);
        drop(h);
        erase(path);
    }
    close_watch();
}
