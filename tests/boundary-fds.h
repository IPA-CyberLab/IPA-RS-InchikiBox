// This mode tests the actual BPF policy with *live test resources*.
// Keep the normal close_range integration test separate. Descriptors 17, 18
// and 19 are test files. All are writable before installing the policy.
enum { AllowedFile = 17, OtherFile = 18, MediaFile = 19, WithState = 1, WithMedia = 2,
       InspectOnly = 4, LockedSource = 8, CabinetPeer = 16 };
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
static _Noreturn void channel_policy(long owner, unsigned count, unsigned slot, unsigned roles) {
    CHECK(bind_parent(owner) && !call(SignalCall, owner, 0, 0));
    worker = slot < count;
    source_reader = !!(roles & LockedSource);
    zip_peer = !!(roles & CabinetPeer);
    CHECK(!zip_peer || (worker && slot == 1 && !source_reader));
    CHECK(!source_reader || (worker && (roles & WithMedia)));
    clients = count;
    int ack[2], ready[2];
    fill_pipe(ack, 'x');
    fill_pipe(ready, 'y');
    linked_archive = !zip_peer;
    pair_input = ack[0];
    pair_output = ready[1];
    inspect_state = roles == InspectOnly;
    state_fd = (roles & (WithState | InspectOnly)) ? AllowedFile : -1;
    media_fd = (roles & WithMedia) ? MediaFile : -1;
    for (unsigned i = 0; i < Clients; ++i) {
        fill_pipe(channels[i].request, 'a' + i);
        fill_pipe(channels[i].reply, 'A' + i);
    }
    if (worker) {
        requests[1] = channels[slot].request[1];
        replies[0] = channels[slot].reply[0];
    }
    // Verify all three files before installing the filter. These are real
    // read/write descriptors, even when the simulated role cannot use them.
    for (int fd = AllowedFile; fd <= MediaFile; ++fd) {
        u8 b = read_fixture(fd);
        CHECK(b == 'A' + fd - AllowedFile);
        CHECK(call(Pwrite, fd, &b, 1) == 1 && !call(DataSync, fd, 0, 0));
        long mapping = map_fixture(fd);
        CHECK(mapping > 0 && *(volatile u8 *)mapping == b);
        CHECK(!call(UnmapHost, mapping, 4096, 0));
    }
    restrict_syscalls();
    check_pipe(ack, source_reader || zip_peer, 0, 'x');
    check_pipe(ready, 0, source_reader || zip_peer, 'y');
    CHECK(call(SignalCall, owner, 0, 0) == -1); // No signal is ever delivered.
    for (unsigned i = 0; i < Clients; ++i) {
        int mediator = !worker && i < count;
        int own = worker && i == slot;
        check_pipe(channels[i].request, mediator, own, 'a' + i);
        check_pipe(channels[i].reply, own, mediator, 'A' + i);
    }
    deny_file(OtherFile);
    if ((worker && !source_reader) || !(roles & WithMedia))
        deny_file(MediaFile);
    else {
        u8 byte = '!';
        CHECK(read_fixture(MediaFile) == 'C');
        CHECK(call(Pwrite, MediaFile, &byte, 1) == -1);
        CHECK(call(Read, MediaFile, &byte, 1) == -1);
        CHECK(call(Write, MediaFile, &byte, 1) == -1);
        CHECK(call(DataSync, MediaFile, 0, 0) == -1);
        CHECK(map_fixture(MediaFile) == -1 && byte == '!');
    }
    if (worker || !(roles & (WithState | InspectOnly)))
        deny_file(AllowedFile);
    else {
        u8 marker = read_fixture(AllowedFile);
        CHECK(marker == 'A');
        CHECK(call(Pwrite, AllowedFile, &marker, 1) == (inspect_state ? -1 : 1));
        CHECK(call(DataSync, AllowedFile, 0, 0) == (inspect_state ? -1 : 0));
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
        // Exercise the powerset of broker grants, also presenting live
        // descriptors to workers which must never receive either grant.
        for (unsigned roles = 0; roles <= InspectOnly; ++roles)
            for (unsigned slot = 0; slot <= count; ++slot) {
                long pid = call(Clone, 17, 0, 0);
                CHECK(pid >= 0);
                if (!pid) {
                    // The parent retains its shared view. The child releases
                    // its inherited test mapping before entering the sandbox.
                    CHECK(!call(UnmapHost, mapping, 4096, 0));
                    channel_policy(owner, count, slot, roles);
                }
                int status;
                CHECK(call(Wait4, pid, &status, 0) == pid);
                if (status)
                    quit(status & 127 ? 252 : status >> 8);
                CHECK(*(volatile u8 *)mapping == 'B' && read_fixture(AllowedFile) == 'A' &&
                      read_fixture(OtherFile) == 'B' && read_fixture(MediaFile) == 'C');
            }
    }
    // Exercise the additional restricted helper with the state, a
    // bystander file and all guest channel pairs open at the barrier.
    long pid = call(Clone, 17, 0, 0);
    CHECK(pid >= 0);
    if (!pid) {
        CHECK(!call(UnmapHost, mapping, 4096, 0));
        channel_policy(owner, Clients, Clients - 1, WithState | WithMedia | LockedSource);
    }
    int status;
    CHECK(call(Wait4, pid, &status, 0) == pid && !status);
    pid = call(Clone, 17, 0, 0);
    CHECK(pid >= 0);
    if (!pid) {
        CHECK(!call(UnmapHost, mapping, 4096, 0));
        channel_policy(owner, Clients, 1, WithState | WithMedia | CabinetPeer);
    }
    CHECK(call(Wait4, pid, &status, 0) == pid && !status);
    CHECK(!call(UnmapHost, mapping, 4096, 0));
    quit(0);
}
