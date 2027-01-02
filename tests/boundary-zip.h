// Use a real decoder with the same three barriers as a pinned session:
// decoder before installer, broker detaches, only then may requests run.
static long drop_zip_fixture(unsigned slot) {
    if (slot != Clients || !worker || zip_peer || state_fd >= 0 || media_fd >= 0)
        return 22;
    for (unsigned i = 0; i < clients; ++i)
        for (unsigned j = 0; j < 2; ++j) {
            u8 info[256];
            if (call(StatFd, channels[i].request[j], info, 0) != -9 ||
                call(StatFd, channels[i].reply[j], info, 0) != -9)
                return 22;
        }
    return 0;
}
static _Noreturn void zip_exchange(long owner, unsigned mode) {
    CHECK(bind_parent(owner));
    worker = 1;
    requests[1] = channels[1].request[1];
    replies[0] = channels[1].reply[0];
    CHECK(zip_peer && zip_packets && zip_output);
    own_delivery(1);
    restrict_syscalls();
    CHECK(call(ProtectDelivery, poll_permission, sizeof *poll_permission, 3) == -1);
    CHECK(call(ProtectDelivery, zip_output, sizeof *zip_output, 3) == -1);
    CHECK(call(Write, pair_input, 0, 0) == -1 && call(Read, pair_output, 0, 0) == -1);
    u8 start;
    CHECK(exact(Read, replies[0], &start, 1) && start == mode);
    CHECK(__atomic_load_n(poll_permission, __ATOMIC_ACQUIRE) == 1);
    if (!mode)
        quit(0); // clean cancellation before the first frame
    ZipCommand cmd = {.count = ZipGroup};
    for (unsigned i = 0; i < cmd.count; ++i) {
        // A one-byte stored block with a distinct marker in each slot.
        const u8 packet[] = {'C', 'K', 1, 1, 0, 0xfe, 0xff, 'A' + i};
        memcpy(zip_packets->bytes[i], packet, sizeof packet);
        cmd.encoded[i] = sizeof packet;
        cmd.plain[i] = 1;
    }
    CHECK(zip_submit(&cmd));
    for (unsigned i = 0; i < cmd.count; ++i)
        CHECK(zip_output->bytes[i][0] == 'A' + i);
    cmd.count = 1;
    zip_packets->bytes[0][7] = 'q';
    CHECK(zip_submit(&cmd) && zip_output->bytes[0][0] == 'q');
    if (mode == 2) {
        cmd.count = ZipGroup + 1;
        CHECK(!zip_submit(&cmd));
    }
    if (mode == 3) {
        zip_packets->bytes[0][2] = 7; // reserved DEFLATE block type
        CHECK(!zip_submit(&cmd));
    }
    quit(0);
}
static _Noreturn void zip_descriptors(const char *arg) {
    static const char name[] = "--zip-fds";
    for (unsigned i = 0; i < sizeof name; ++i)
        CHECK(arg[i] == name[i]);
    CHECK(prepare_process() && close_extra_files());
    long owner = call(HostPid, 0, 0, 0);
    clients = Clients;
    for (unsigned i = 0; i < clients; ++i) {
        CHECK(!call(Pipe2, channels[i].request, 0, 0));
        CHECK(!call(Pipe2, channels[i].reply, 0, 0));
    }
    for (u8 mode = 0; mode != 4; ++mode) {
        start_zip(owner, drop_zip_fixture);
        CHECK(allocate_poll_permission() > 0 && !*poll_permission);
        CHECK(zip_peer && zip_pid > 0);
        long pid = call(Clone, 17, 0, 0);
        CHECK(pid >= 0);
        if (!pid)
            zip_exchange(owner, mode);
        int in = pair_input, out = pair_output;
        detach_zip();
        __atomic_store_n(poll_permission, 1, __ATOMIC_RELEASE);
        CHECK(!zip_packets && !zip_output && !zip_peer && !pair_input && !pair_output);
        u8 st[256];
        CHECK(call(StatFd, in, st, 0) == -9 && call(StatFd, out, st, 0) == -9);
        CHECK(exact(Write, channels[1].reply[1], &mode, 1));
        int status;
        CHECK(call(Wait4, pid, &status, 0) == pid && !status);
        finish_zip();
        own_delivery(Clients);
        CHECK(!poll_permission);
        CHECK(!zip_pid);
    }
    quit(0);
}
