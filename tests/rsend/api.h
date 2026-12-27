// Observe the allocation after one operation per fresh file. Avoid carrying
// a prior growth decision between adjacent lengths.
#include "../ryresize/api.h"
enum { Extend, AfterWrite, SetSame, Grow, Overwrite, Truncate, Zero, Shrink };
static inline void border(const W *path, U mode, U at) {
    CHECK(CreateDirectoryW(ROOT, 0), 82);
    for (U n = at - 16; n <= at + 6; n++) {
        H h = writable(path, 1);
        if (mode == SetSame)
            write_length(h, n);
        if (mode == AfterWrite || mode == Grow)
            write_length(h, 1);
        if (mode >= Overwrite) {
            write_length(h, 1001);
            if (mode == Overwrite || mode == Truncate) {
                drop(h);
                h = writable(path, mode == Overwrite ? 2 : 5);
            } else if (mode == Zero) {
                CHECK(SetFilePointerEx(h, 0, 0, 0) && SetEndOfFile(h), 83);
            }
        }
        if (mode == Extend || mode == AfterWrite || mode == SetSame || mode == Shrink)
            CHECK(SetFilePointerEx(h, n, 0, 0) && SetEndOfFile(h), 84);
        else
            write_length(h, mode == Grow ? n - 1 : n);
        CHECK(FlushFileBuffers(h), 85);
        sample_stream(h);
        drop(h);
        h = writable(path, 3);
        sample_stream(h);
        drop(h);
        erase(path);
    }
    close_watch();
}
