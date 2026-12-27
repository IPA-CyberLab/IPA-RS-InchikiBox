// This mode tests the actual BPF policy with *live test resources*.
// Keep the normal close_range integration test separate. Descriptors 17 and
// 18 are opened by tests/isolation on its two private disposable files.
enum { AllowedFile = 17, OtherFile = 18 };
static u8 read_fixture(unsigned fd) {
    u8 byte = 0;
    CHECK(call(Pread, fd, &byte, 1) == 1);
    return byte;
}
static long map_fixture(unsigned fd) {
    return sys(Map, 0, 4096, 1, 1, fd); // MAP_SHARED, PROT_READ, offset zero
}
static void deny_file(unsigned fd) {
    u8 byte = '!';
    CHECK(call(Pread, fd, &byte, 1) == -1);
    CHECK(call(Pwrite, fd, &byte, 1) == -1);
    CHECK(call(DataSync, fd, 0, 0) == -1);
    CHECK(call(Read, fd, &byte, 1) == -1);
    CHECK(call(Write, fd, &byte, 1) == -1);
    CHECK(map_fixture(fd) == -1 && byte == '!');
}
static void fill_pipe(int *fds, u8 marker) {
    u8 result = 0;
    CHECK(!call(Pipe2, fds, 0x800, 0)); // Never block on an unexpected read.
    CHECK(call(Write, fds[1], &marker, 1) == 1 && call(Read, fds[0], &result, 1) == 1);
    CHECK(result == marker && call(Write, fds[1], &marker, 1) == 1);
}
static void check_pipe(int *fds, int can_read, int can_write, u8 marker) {
    u8 byte = '!';
    CHECK(call(Read, fds[0], &byte, 1) == (can_read ? 1 : -1));
    CHECK(byte == (can_read ? marker : '!'));
    CHECK(call(Write, fds[1], &byte, 1) == (can_write ? 1 : -1));
}
static _Noreturn void channel_policy(long owner, unsigned count, unsigned slot, int persistent) {
    CHECK(bind_parent(owner) && !call(SignalCall, owner, 0, 0));
    worker = slot < count;
    clients = count;
    state_fd = persistent ? AllowedFile : -1;
    for (unsigned i = 0; i < Clients; ++i) {
        fill_pipe(channels[i].request, 'a' + i);
        fill_pipe(channels[i].reply, 'A' + i);
    }
    if (worker) {
        requests[1] = channels[slot].request[1];
        replies[0] = channels[slot].reply[0];
    }
    // Verify both files before installing the filter. These are real
    // read/write descriptors, even when the simulated role cannot use them.
    for (int fd = AllowedFile; fd <= OtherFile; ++fd) {
        u8 b = read_fixture(fd);
        CHECK(b == (fd == AllowedFile ? 'A' : 'B'));
        CHECK(call(Pwrite, fd, &b, 1) == 1 && !call(DataSync, fd, 0, 0));
        long mapping = map_fixture(fd);
        CHECK(mapping > 0 && *(volatile u8 *)mapping == b);
        CHECK(!call(UnmapHost, mapping, 4096, 0));
    }
    restrict_syscalls();
    CHECK(call(SignalCall, owner, 0, 0) == -1); // No signal is ever delivered.
    for (unsigned i = 0; i < Clients; ++i) {
        int mediator = !worker && i < count;
        int own = worker && i == slot;
        check_pipe(channels[i].request, mediator, own, 'a' + i);
        check_pipe(channels[i].reply, own, mediator, 'A' + i);
    }
    deny_file(OtherFile);
    if (worker || !persistent)
        deny_file(AllowedFile);
    else {
        u8 marker = read_fixture(AllowedFile);
        CHECK(marker == 'A' && call(Pwrite, AllowedFile, &marker, 1) == 1);
        CHECK(!call(DataSync, AllowedFile, 0, 0));
        CHECK(map_fixture(AllowedFile) == -1);
        CHECK(call(Read, AllowedFile, &marker, 1) == -1);
        CHECK(call(Write, AllowedFile, &marker, 1) == -1);
    }
    quit(0);
}
static _Noreturn void live_descriptors(const char *mode) {
    static const char expected[] = "--live-fds";
    for (unsigned i = 0; i < sizeof expected; ++i)
        CHECK(mode[i] == expected[i]);
    CHECK(prepare_process());
    long owner = call(HostPid, 0, 0, 0);
    CHECK(owner > 0 && read_fixture(AllowedFile) == 'A' && read_fixture(OtherFile) == 'B');
    long mapping = map_fixture(OtherFile);
    CHECK(mapping > 0 && *(volatile u8 *)mapping == 'B');
    for (unsigned count = 1; count <= Clients; ++count) {
        // All workers, then a broker with a state file and one without.
        for (unsigned slot = 0; slot <= count + 1; ++slot) {
            long pid = call(Clone, 17, 0, 0);
            CHECK(pid >= 0);
            if (!pid) {
                // The parent retains its shared view. The child releases
                // its inherited test mapping before entering the sandbox.
                CHECK(!call(UnmapHost, mapping, 4096, 0));
                channel_policy(owner, count, slot, slot <= count);
            }
            int status;
            CHECK(call(Wait4, pid, &status, 0) == pid);
            if (status)
                quit(status & 127 ? 252 : status >> 8);
            CHECK(*(volatile u8 *)mapping == 'B' && read_fixture(AllowedFile) == 'A' &&
                  read_fixture(OtherFile) == 'B');
        }
    }
    CHECK(!call(UnmapHost, mapping, 4096, 0));
    quit(0);
}
