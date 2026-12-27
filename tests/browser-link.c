// Test-only replacement for the client's SSH local forward. This executable
// is separate from seat. It can only bind IPv4 loopback on an ephemeral
// port and forward to the named web socket in an owned private directory.
#include "../src/seat_io.h"
enum {
    GetName = Audit == 0xc000003e ? 51 : 204,
    SockPair = Audit == 0xc000003e ? 53 : 199,
    Fcntl = Audit == 0xc000003e ? 72 : 25,
    Endpoints = 16
};
typedef struct {
    u16 family, port;
    u8 ip[4], zero[8];
} Loopback;
typedef struct {
    u8 bytes[16384];
    unsigned sent, used;
} Pending;
// The bytes buffered at side i are always headed to i^1. Stop reading
// that side until the other socket accepts the whole buffer.
static PollFd peers[Endpoints];
static Pending data[Endpoints];
static int pump(unsigned i, int event) {
    Pending *in = &data[i], *out = &data[i ^ 1];
    if (event & Input && !in->used) {
        long n = io(Read, peers[i].fd, in->bytes, sizeof in->bytes);
        if (n == 0 || (n < 0 && n != -11))
            return 0;
        if (n > 0)
            in->used = n;
    }
    if (event & Output && out->used) {
        long n = io(SendTo, peers[i].fd, out->bytes + out->sent, out->used - out->sent);
        if (n == 0 || (n < 0 && n != -11))
            return 0;
        if (n > 0) {
            out->sent += n;
            if (out->sent == out->used)
                out->sent = out->used = 0;
        }
    }
    return 1;
}
static u16 interest(unsigned i) {
    return (data[i].used ? 0 : Input) | (data[i ^ 1].used ? Output : 0);
}
static void forget(unsigned i) {
    for (unsigned s = i; s < i + 2; s++) {
        call(Close, peers[s].fd, 0, 0);
        peers[s].fd = -1;
        memset(&data[s], 0, sizeof data[s]);
    }
}
static void attach_pair(int listener, const char *dir) {
    long local = sys(Accept4, listener, 0, 0, Nonblock | Cloexec, 0);
    if (local == -11 || local == -4)
        return;
    if (local < 3)
        die("local test client");
    unsigned i = 0;
    while (i < Endpoints && peers[i].fd >= 0)
        i += 2;
    if (i == Endpoints) {
        call(Close, local, 0, 0);
        return;
    }
    int web = named_endpoint(dir, 0, &web_addr);
    if (call(Fcntl, web, 4, Nonblock))
        die("nonblocking web link");
    peers[i].fd = local;
    peers[i + 1].fd = web;
}
static int loopback(void) {
    Loopback addr = {2, 0, {127, 0, 0, 1}, {0}};
    unsigned size = sizeof addr;
    int listener = call(Socket, 2, 1 | Nonblock | Cloexec, 0);
    if (listener < 3 || call(Bind, listener, &addr, size) || call(Listen, listener, 8, 0) ||
        call(GetName, listener, &addr, &size) || size != sizeof addr)
        die("bind test client loopback");
    unsigned port = (addr.port >> 8) | ((addr.port & 255) << 8);
    if (port < 1024)
        die("unexpected local test port");
    char digits[6];
    unsigned from = 5;
    digits[from] = '\n';
    while (port) {
        digits[--from] = '0' + port % 10;
        port /= 10;
    }
    if (!emit(1, digits + from, sizeof digits - from))
        die("test client port");
    return listener;
}
static void selftest(void) {
    // No TCP listener for this check. Exercise both directions, bounded
    // read-ahead, tail writes and teardown with private socket pairs.
    int a[2], b[2];
    if (sys(SockPair, 1, 1 | Nonblock, 0, (long)a, 0) ||
        sys(SockPair, 1, 1 | Nonblock, 0, (long)b, 0))
        die("test socket pairs");
    peers[0].fd = a[0];
    peers[1].fd = b[0];
    u8 buf[8] = {0};
    if (!emit(a[1], "hello", 5) || !emit(b[1], "seat", 4) || !pump(0, Input) || !pump(1, Input) ||
        interest(0) != Output || interest(1) != Output || data[0].used != 5 || data[1].used != 4)
        die("forward buffers");
    data[0].sent = 1;
    if (!pump(0, Output) || !pump(1, Output) || interest(0) != Input || interest(1) != Input ||
        io(Read, a[1], buf, 4) != 4 || !equal((char *)buf, "seat") || io(Read, b[1], buf, 4) != 4 ||
        !equal((char *)buf, "ello"))
        die("forward transfer");
    call(Close, a[1], 0, 0);
    if (pump(0, Input))
        die("forward disconnect");
    forget(0);
    if (data[0].bytes[0] || data[1].bytes[0] || peers[0].fd != -1 || peers[1].fd != -1 ||
        io(Read, b[1], buf, 1) != 0)
        die("forward cleanup");
    quit(0);
}
void boot(long *args) {
    if (args[0] == 1)
        selftest();
    if (args[0] != 3 || !equal((char *)args[2], "--test-client"))
        quit(2);
    u64 none[2] = {0};
    if (call(Limit, 0, 4, none) || call(Prctl, 38, 1, 0) || call(Prctl, 4, 0, 0))
        die("protect test client");
    int listener = loopback();
    for (unsigned i = 0; i < Endpoints; i++)
        peers[i].fd = -1;
    PollFd watching[Endpoints + 2];
    watching[Endpoints] = (PollFd){listener, Input, 0};
    watching[Endpoints + 1] = (PollFd){0, Input, 0};
    for (;;) {
        for (unsigned i = 0; i < Endpoints; i++) {
            u16 events = interest(i);
            // A hung-up socket is always ready. Pause its poll entry
            // while the receiver is still draining the last buffer.
            watching[i] = (PollFd){events ? peers[i].fd : -1, events, 0};
        }
        wait_io(watching, Endpoints + 2);
        if (watching[Endpoints + 1].ready)
            quit(0);
        for (unsigned i = 0; i < Endpoints; i += 2) {
            if (peers[i].fd < 0)
                continue;
            int alive = 1;
            for (unsigned side = i; side < i + 2; side++) {
                unsigned event = watching[side].ready;
                // A reply can arrive together with hangup. Drain it
                // completely before closing the client-side socket.
                if ((event & 8) || (event & 32) || !pump(side, event | ((event & 16) ? Input : 0)))
                    alive = 0;
            }
            if (!alive)
                forget(i);
        }
        if (watching[Endpoints].ready & Input)
            attach_pair(listener, (char *)args[3]);
    }
}
