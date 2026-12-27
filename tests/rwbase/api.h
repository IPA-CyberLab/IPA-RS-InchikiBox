// Track the lifetime of explicit and implicit allocation. Each sample
// reads AllocationSize and EndOfFile independently of file position.
#include "../rvbase/api.h"
enum { Linear, EndOfFile, Alternate, FirstOnly, ReopenEach, SwitchOnce, Gap, ReserveFirst };
static inline void change_end(H h, U end) {
    CHECK(SetFilePointerEx(h, end, 0, 0) && SetEndOfFile(h), 85);
}
static inline void step_sample(H writer, H peer) {
    sample_stream(writer);
    sample_stream(peer);
    position(writer);
    position(peer);
}
static inline void finish_pair(H f, H g) {
    drop(f);
    sample_stream(g);
    drop(g);
    H h = writable(name_alloc, 3);
    sample_stream(h);
    drop(h);
    erase(name_alloc);
    close_watch();
}
static inline void progress(U row, U mode) {
    static const U sizes[][12] = {
        {4096, 1, 4095, 4096, 1, 4096, 8192, 1, 4096, 4096, 8192, 4096},
        {1, 7, 616, 16, 1, 1, 3454, 1, 4095, 1, 4095, 1},
        {8192, 8192, 8192, 8192, 8192, 8192, 8192, 0},
        {1001, 8192, 3, 5000, 5000, 4096, 5000, 1, 2000, 5000, 4095, 8192},
        {641, 4056, 9, 364, 8100, 123, 7001, 100, 6012, 5901, 2, 90}};
    CHECK(CreateDirectoryW(ROOT, 0), 82);
    H f = writable(name_alloc, 1);
    if (mode == ReserveFirst)
        allocate(f, 0, 8193, 8);
    H g = writable(name_alloc, 3);
    U end = 0;
    for (U i = 0; i < 12 && sizes[row][i]; i++) {
        if (i && (mode == ReopenEach || (mode == SwitchOnce && i == 1))) {
            drop(f);
            drop(g);
            f = writable(name_alloc, 3);
            g = writable(name_alloc, 3);
        }
        H writer = ((mode == Alternate && (i & 1)) || (mode == FirstOnly && i)) ? g : f;
        if (mode == Gap)
            end += 317;
        CHECK(SetFilePointerEx(writer, end, 0, 0), 83);
        end += sizes[row][i];
        if (mode == EndOfFile)
            change_end(writer, end);
        else
            write_length(writer, sizes[row][i]);
        step_sample(f, g);
    }
    finish_pair(f, g);
}
static inline void change(U nt, U initial) {
    CHECK(CreateDirectoryW(ROOT, 0), 82);
    H f = writable(name_alloc, 1);
    write_length(f, initial);
    H g = writable(name_alloc, 3);
    step_sample(f, g);
    allocate(g, nt, 16383, 8);
    step_sample(f, g);
    change_end(f, initial);
    step_sample(f, g);
    change_end(g, initial - 1);
    step_sample(f, g);
    change_end(f, initial + 1);
    step_sample(f, g);
    allocate(g, nt, 16383, 8);
    change_end(f, 5001);
    step_sample(f, g);
    allocate(g, nt, 4095, 8);
    step_sample(f, g);
    write_length(f, 1);
    step_sample(f, g);
    allocate(f, nt, 0, 8);
    step_sample(f, g);
    write_length(g, 1);
    step_sample(f, g);
    finish_pair(f, g);
}
static inline void within(U nt, U initial) {
    CHECK(CreateDirectoryW(ROOT, 0), 82);
    H h = writable(name_alloc, 1);
    write_length(h, initial);
    H g = writable(name_alloc, 3);
    for (U i = initial - 1; i <= initial + 8; i++) {
        allocate(h, nt, i, 8);
        sample_stream(h);
        sample_stream(g);
    }
    finish_pair(h, g);
}
