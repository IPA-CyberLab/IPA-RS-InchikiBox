// FILE_ALLOCATION_INFO and FILE_ALLOCATION_INFORMATION both carry one
// signed 64-bit size. Observe the status block separately from LastError.
#include "../ryresize/api.h"
API int SetFileInformationByHandle(H, U, const void *, U);
API U NtSetInformationFile(H, void *, const void *, U, U);
static inline void allocate(H h, U nt, Q bytes, U n) {
    Q io[] = {0x1122334455667788ull, 0x33445566778899aaull};
    Q value[2] = {bytes, 0};
    SetLastError(0x2301);
    U status = nt ? NtSetInformationFile(h, io, value, n, 19)
                  : (U)SetFileInformationByHandle(h, 5, value, n);
    U error = GetLastError();
    note(status);
    note(error);
    note((U)io[0]);
    note((U)(io[0] >> 32));
    note((U)io[1]);
}
static inline void position(H h) {
    Q p;
    CHECK(SetFilePointerEx(h, 0, &p, 1), 81);
    note((U)p);
}
static const W name_alloc[] = ROOT u"\\明日";
static inline void commit_size(U nt, U initial, U range) {
    static const Q cases[][7] = {{0, 1, 7, 8, 9, 16, 32},
                                 {511, 624, 632, 633, 640, 641, 744},
                                 {1001, 4095, 4096, 4097, 8192, 8193, 16384},
                                 {0, 1, 31, 32, 1001, 4096, 4097},
                                 {0, 1, 1023, 4095, 4096, 4097, 4999}};
    CHECK(CreateDirectoryW(ROOT, 0), 82);
    for (U i = 0; i < 7; i++) {
        H h = writable(name_alloc, 1);
        if (initial)
            write_length(h, initial);
        allocate(h, nt, cases[range][i], 8);
        sample_stream(h);
        position(h);
        CHECK(FlushFileBuffers(h), 83);
        sample_stream(h);
        drop(h);
        h = writable(name_alloc, 3);
        sample_stream(h);
        drop(h);
        erase(name_alloc);
    }
    close_watch();
}
static inline void handle_bounds(U nt) {
    CHECK(CreateDirectoryW(ROOT, 0), 84);
    H f = writable(name_alloc, 1);
    write_length(f, 65);
    H reader = CreateFileW(name_alloc, 0x80000000u, 7, 0, 3, 128, 0);
    H attr = CreateFileW(name_alloc, 128, 7, 0, 3, 128, 0);
    CHECK(reader != Invalid && attr != Invalid, 85);
    allocate(reader, nt, 0, 8);
    allocate(attr, nt, 80, 8);
    allocate(f, nt, 12, 0);
    allocate(f, nt, 12, 7);
    allocate(f, nt, ~0ull, 8);
    allocate(f, nt, 1ull << 63, 8);
    sample_stream(f);
    allocate(f, nt, 8193, 16);
    sample_stream(f);
    sample_stream(reader);
    position(f);
    position(reader);
    allocate(f, nt, 1, 8);
    sample_stream(f);
    sample_stream(reader);
    position(f);
    position(reader);
    drop(f);
    sample_stream(reader);
    drop(attr);
    drop(reader);
    H last = writable(name_alloc, 3);
    sample_stream(last);
    drop(last);
    erase(name_alloc);
    close_watch();
}
static inline void allocation_lifetime(U nt, U initial, U reservation) {
    CHECK(CreateDirectoryW(ROOT, 0), 86);
    H f = writable(name_alloc, 1);
    if (initial)
        write_length(f, initial);
    H other = writable(name_alloc, 3);
    sample_stream(f);
    allocate(f, nt, reservation, 8);
    sample_stream(f);
    sample_stream(other);
    write_length(f, 1);
    sample_stream(f);
    sample_stream(other);
    CHECK(FlushFileBuffers(f), 87);
    sample_stream(f);
    drop(f);
    sample_stream(other);
    drop(other);
    f = writable(name_alloc, 3);
    sample_stream(f);
    CHECK(SetFilePointerEx(f, 7, 0, 0) && SetEndOfFile(f), 88);
    sample_stream(f);
    drop(f);
    f = writable(name_alloc, 3);
    sample_stream(f);
    drop(f);
    erase(name_alloc);
    close_watch();
}
