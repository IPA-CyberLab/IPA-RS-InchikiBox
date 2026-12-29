// Check both layers on disposable files with real writable descriptors.
// The parent checks the resulting bytes outside the filtered process.
static _Noreturn void cache_descriptors(const char *mode) {
    static const char expected[] = "--cache-fds";
    for (unsigned i = 0; i < sizeof expected; ++i)
        CHECK(mode[i] == expected[i]);
    CHECK(prepare_process() && read_fixture(AllowedFile) == 'A' && read_fixture(OtherFile) == 'B');
    archive_capacity = 4 * 1024 * 1024;
    unsigned low, high, start, last;
    CHECK(!cache_limits(ArchiveChunk - 1, ArchiveChunk, ArchiveChunk, &low, &high));
    CHECK(!cache_limits(ArchiveChunk, ~0u, ArchiveChunk, &low, &high));
    CHECK(!cache_limits(~0u, ArchiveChunk, ArchiveChunk, &low, &high));
    CHECK(!cache_limits(ArchiveChunk + 1, ArchiveChunk, ArchiveChunk, &low, &high));
    CHECK(cache_limits(ArchiveChunk, archive_capacity - ArchiveChunk, ArchiveChunk, &low, &high));
    CHECK(cache_limits(2 * ArchiveChunk + 1, 3 * ArchiveChunk, ArchiveChunk, &start, &last));
    CHECK(start == StateBytes + 3 * CacheFrame && last == start + CacheFrame &&
          low < start && high > last);
    u8 *data = reserve(CacheFrame);
    memset(data, 0x5b, CacheFrame);
    int pair[2], ack[2], ready[2], bystander[2];
    fill_pipe(ack, 'x');
    fill_pipe(ready, 'y');
    fill_pipe(bystander, 'z');
    CHECK(!call(Pipe2, pair, 0x800, 0));
    long owner = call(HostPid, 0, 0, 0), pid = call(Clone, 17, 0, 0);
    CHECK(pid >= 0);
    if (!pid) {
        CHECK(bind_parent(owner) && !call(ProtectDelivery, data, CacheFrame, 1));
        int fd = AllowedFile;
        linked_archive = 1;
        pair_output = ack[1];
        pair_input = fd;
        CHECK(!cache_filter(pair[0], pair[1], fd, data, low, high, 1));
        pair_input = pair_output;
        CHECK(!cache_filter(pair[0], pair[1], fd, data, low, high, 1));
        pair_input = pair[0];
        CHECK(!cache_filter(pair[0], pair[1], fd, data, low, high, 1));
        pair_input = ready[0];
        CHECK(!cache_filter(pair[0], pair[1], fd, data, StateBytes - 1, high, 1));
        CHECK(!cache_filter(pair[0], pair[1], fd, data, low, low - 1, 1));
        CHECK(!cache_filter(pair[0], pair[1], fd, data, low, high + 1, 1));
        CHECK(cache_filter(pair[0], pair[1], fd, data, low, high, 1));
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame, 0, 0) == -1);
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame, low - 1, 0) == -1);
        CHECK(call(Prctl, 3, 0, 0) == -1);
        CHECK(cache_filter(pair[0], pair[1], fd, data, start, last, 0));
        CHECK(!cache_filter(pair[0], pair[1], fd, data, low, high, 1));
        CHECK(call(Read, fd, data, 1) == -1 && call(Write, fd, data, 1) == -1);
        CHECK(call(Pread, fd, data, 1) == -1 && call(DataSync, fd, 0, 0) == -1);
        CHECK(map_fixture(fd) == -1 && call(ProtectDelivery, data, CacheFrame, 3) == -1);
        CHECK(call(OpenAt, -100, "/", 0) == -1 && call(Socket, 2, 1, 0) == -1);
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame, start - 1, 0) == -1);
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame, last + 1, 0) == -1);
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame, (1ul << 32) | start, 0) == -1);
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame - 1, start, 0) == -1);
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame + 1, start, 0) == -1);
        CHECK(sys(Pwrite, fd, (long)data + 1, CacheFrame, start, 0) == -1);
        CHECK(sys(Pwrite, OtherFile, (long)data, CacheFrame, start, 0) == -1);
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame, start, 0) == CacheFrame);
        CHECK(sys(Pwrite, fd, (long)data, CacheFrame, last, 0) == CacheFrame);
        check_pipe(ack, 0, 1, 'x');
        check_pipe(ready, 1, 0, 'y');
        check_pipe(bystander, 0, 0, 'z');
        u8 stamp = 0;
        CHECK(call(Write, pair[1], data, 1) == 1 && call(Read, pair[0], &stamp, 1) == 1 &&
              stamp == 0x5b);
        quit(0);
    }
    int status;
    CHECK(call(Wait4, pid, &status, 0) == pid && !status);
    CHECK(read_fixture(AllowedFile) == 'A' && read_fixture(OtherFile) == 'B');
    u8 probe;
    CHECK(sys(Pread, AllowedFile, (long)&probe, 1, start - 1, 0) == 1 && !probe);
    CHECK(sys(Pread, AllowedFile, (long)&probe, 1, last + CacheFrame, 0) == 0);
    for (unsigned pos = start; pos <= last; pos += CacheFrame) {
        memset(data, 0, CacheFrame);
        CHECK(sys(Pread, AllowedFile, (long)data, CacheFrame, pos, 0) == CacheFrame);
        for (unsigned j = 0; j < CacheFrame; ++j)
            CHECK(data[j] == 0x5b);
    }
    quit(0);
}
