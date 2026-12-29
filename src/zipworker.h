// A single auxiliary process can decode MSZIP for the pinned installation.
// It has no state or media descriptor, no worker channels, and no syscalls
// other than the two ends of its private control channel and exit.
#include "cabgroup.h"
static long zip_pid;
static ZipPackets *zip_packets;
static ZipOutput *zip_output;

static _Noreturn void decode_cabinet(void) {
    ZipDecoder decoder = {0};
    for (;;) {
        ZipCommand command;
        long got = transfer(Read, replies[0], &command, sizeof command);
        if (!got)
            quit(0);
        if (got < 0 || (unsigned long)got > sizeof command ||
            !exact(Read, replies[0], (u8 *)&command + got, sizeof command - got))
            quit(255);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        u8 ok = zip_decode_group(&decoder, &command, zip_packets, zip_output, PackageBytes);
        __atomic_thread_fence(__ATOMIC_RELEASE);
        if (!exact(Write, requests[1], &ok, 1))
            quit(255);
        if (!ok)
            quit(0); // Malformed input. No other block may reuse the history.
    }
}
static int zip_submit(const ZipCommand *cmd) {
    u8 ok = 0;
    if (!zip_peer || !worker)
        return 0;
    __atomic_thread_fence(__ATOMIC_RELEASE);
    if (!exact(Write, pair_output, (void *)cmd, sizeof *cmd) ||
        !exact(Read, pair_input, &ok, 1) || ok != 1)
        return 0;
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    return 1;
}
static void start_zip(long owner, long (*allocate_worker)(unsigned)) {
    int to[2], from[2];
    if (!allocate_worker || state_fd >= 0 || media_fd >= 0 || zip_pid || zip_peer ||
        call(Pipe2, to, 0, 0) || call(Pipe2, from, 0, 0))
        fail("cabinet channels", 0);
    long input = sys(Map, 0, sizeof *zip_packets, 3, 0x21, -1);
    long output = sys(Map, 0, sizeof *zip_output, 3, 0x21, -1);
    if (input <= 0 || output <= 0)
        fail("cabinet pages", 0);
    zip_packets = (ZipPackets *)input;
    zip_output = (ZipOutput *)output;
    long pid = sys(Clone, 17, 0, 0, 0, 0);
    if (pid < 0)
        fail("cabinet clone", -pid);
    if (pid) {
        if (call(Close, from[1], 0, 0) || call(Close, to[0], 0, 0) ||
            call(ProtectDelivery, output, sizeof *zip_output, 1))
            fail("cabinet return channel", 0);
        zip_pid = pid;
        pair_input = from[0];
        pair_output = to[1];
        zip_peer = 1;
        return;
    }
    if (!bind_parent(owner) || call(Prctl, 3, 0, 0) || call(Close, from[0], 0, 0) ||
        call(Close, to[1], 0, 0) || call(ProtectDelivery, input, sizeof *zip_packets, 1))
        quit(255);
    worker = 1;
    own_delivery(Clients);
    replies[0] = to[0];
    requests[1] = from[1];
    for (unsigned j = 0; j < clients; ++j)
        for (unsigned end = 0; end < 2; ++end)
            if (call(Close, channels[j].request[end], 0, 0) ||
                call(Close, channels[j].reply[end], 0, 0))
                quit(255);
    for (int fd = 0; fd < 3; ++fd)
        if (call(Close, fd, 0, 0))
            quit(255);
    // Clients is one past the last worker slot. Drop all PE snapshots
    // and argument buffers. Do not reserve an interpreter in the decoder.
    if (allocate_worker(Clients))
        quit(255);
    restrict_syscalls();
    if (call(ProtectDelivery, input, sizeof *zip_packets, 3) != -1)
        quit(255);
    decode_cabinet();
}
// Called immediately after the installer clone, before the next worker,
// helper, volume or read-only medium can be created.
static void detach_zip(void) {
    if (call(Close, pair_input, 0, 0) || call(Close, pair_output, 0, 0) ||
        call(UnmapHost, zip_packets, sizeof *zip_packets, 0) ||
        call(UnmapHost, zip_output, sizeof *zip_output, 0))
        fail("cabinet detach", 0);
    zip_peer = 0;
    pair_input = pair_output = 0;
    zip_packets = 0;
    zip_output = 0;
}
static void finish_zip(void) {
    int status = 0;
    long usage[32] = {0};
    if (sys(Wait4, zip_pid, (long)&status, 0, (long)usage, 0) != zip_pid)
        fail("cabinet wait", 0);
    report_helper(HelperCount, status, usage);
    zip_pid = 0;
    if (status)
        fail("cabinet decoder", status);
}
