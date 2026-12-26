// Fixed-size records. No guest pointer, path, handle or syscall number crosses IPC.
enum { Input = 1, Output, ErrorOutput, Diagnostic, Chunk = 256 };
typedef struct {
    u32 op, n;
    u8 data[Chunk];
} Message;
static int input_pipe;
static int requests[2], replies[2], worker;
static long transfer(int op, int fd, void *data, unsigned n) {
    long r;
    do
        r = call(op, fd, data, n);
    while (r == -4);
    return r;
}
static int exact(int op, int fd, void *data, unsigned n) {
    while (n) {
        long r = transfer(op, fd, data, n);
        if (r <= 0)
            return 0;
        data = (u8 *)data + r;
        n -= r;
    }
    return 1;
}
static void say(const char *s) {
    unsigned n = 0;
    while (n < Chunk && s[n])
        n++;
    if (!worker) {
        exact(Write, 2, (void *)s, n);
        return;
    }
    Message msg = {Diagnostic, n, {0}};
    for (unsigned i = 0; i < n; i++)
        msg.data[i] = s[i];
    if (!exact(Write, requests[1], &msg, sizeof msg))
        quit(255);
}
static void hex(u64 x) {
    char buf[19] = "0x0000000000000000";
    for (int i = 17; i >= 2; i--, x >>= 4)
        buf[i] = "0123456789abcdef"[x & 15];
    say(buf);
}
static _Noreturn void fail(const char *s, u64 x);
static void restrict_syscalls(void) {
    struct filter {
        u16 code;
        u8 yes, no;
        u32 k;
    };
    // seccomp_data offsets: nr 0, arch 4, args[0] 16 (little-endian).
#define ALLOW_FD(op, fd)                                                                           \
    {21, 0, 3, op}, {32, 0, 0, 16}, {21, 0, 1, fd}, {6, 0, 0, 0x7fff0000}, {                       \
        32, 0, 0, 0                                                                                \
    }
    unsigned in = worker ? replies[0] : requests[0], out = worker ? requests[1] : replies[1];
    struct filter f[] = {{32, 0, 0, 4},
                         {21, 1, 0, Audit},
                         {6, 0, 0, 0},
                         {32, 0, 0, 0},
                         {21, 0, 1, Exit},
                         {6, 0, 0, 0x7fff0000},
                         ALLOW_FD(Read, in),
                         ALLOW_FD(Write, out),
                         ALLOW_FD(Read, worker ? in : 0),
                         ALLOW_FD(Write, worker ? out : 1),
                         ALLOW_FD(Write, worker ? out : 2),
                         {21, 0, 1, worker ? Exit : Wait4},
                         {6, 0, 0, 0x7fff0000},
                         {6, 0, 0, 0x50001}};
#undef ALLOW_FD
    struct {
        u16 count;
        struct filter *code;
    } prog = {sizeof f / sizeof *f, f};
    if (call(Prctl, 38, 1, 0) || call(Prctl, 22, 2, &prog))
        fail("seccomp setup", worker);
    if (sys(Map, 0, 4096, 3, 0x22, -1) != -1 || call(Socket, 2, 1, 0) != -1 ||
        call(OpenAt, -100, "/", 0) != -1 || call(Clone, -1, 0, 0) != -1 ||
        call(Write, 999, 0, 0) != -1 || call(Read, 999, 0, 0) != -1)
        fail("seccomp self-test", worker);
}
static _Noreturn void broker(long pid) {
    call(Close, requests[1], 0, 0);
    call(Close, replies[0], 0, 0);
    restrict_syscalls();
    if (!exact(Write, replies[1], "!", 1))
        quit(255);
    Message msg;
    unsigned budget = 65536;
    while (exact(Read, requests[0], &msg, sizeof msg)) {
        if (!msg.n || msg.n > Chunk || msg.n > budget)
            fail("IPC length", msg.n);
        budget -= msg.n;
        if (msg.op == Diagnostic) {
            if (!exact(Write, 2, msg.data, msg.n))
                quit(255);
            continue;
        }
        long done;
        if (msg.op == Input)
            done = transfer(Read, 0, msg.data, msg.n);
        else if (msg.op == ErrorOutput)
            done = transfer(Write, 2, msg.data, msg.n);
        else if (msg.op == Output)
            done = transfer(Write, 1, msg.data, msg.n);
        else
            fail("IPC operation", msg.op);
        if (done < 0)
            fail("host pipe error", -done);
        msg.n = done;
        if (!exact(Write, replies[1], &msg, sizeof msg))
            fail("IPC reply", 0);
    }
    int status = 0;
    if (call(Wait4, pid, &status, 0) != pid || (status & 127))
        fail("worker death", status);
    quit(status >> 8);
}
static void isolate(void) {
    // Inherited sockets would bypass a socket-creation ban via read/write.
    for (int fd = 0; fd < 3; fd++) {
        u8 stat[256];
        if (call(StatFd, fd, stat, 0))
            fail("missing stdio", fd);
        unsigned off = Audit == 0xc000003e ? 24 : 16;
        int type = stat[off + 1] & 0xf0;
        if (fd == 0)
            input_pipe = type == 0x10;
        if (type != 0x10 && type != 0x20 && type != 0x80)
            fail("unsafe stdio", fd);
    }
    // Cap CPU seconds per process. Guest memory is further bounded by the VM.
    u64 cpu[2] = {2, 2}, address[2] = {32ul << 20, 32ul << 20};
    if (call(Limit, 0, 0, cpu) || call(Limit, 0, 9, address))
        fail("resource limits", 0);
    if (call(Pipe2, requests, 0, 0) || call(Pipe2, replies, 0, 0) || requests[0] < 3)
        fail("need stdio and two pipes", 0);
    long pid = sys(Clone, 17, 0, 0, 0, 0);
    if (pid < 0)
        fail("clone", -pid);
    if (pid)
        broker(pid);
    worker = 1;
    call(Close, requests[0], 0, 0);
    call(Close, replies[1], 0, 0);
    for (int i = 0; i < 3; i++)
        call(Close, i, 0, 0);
    restrict_syscalls();
    char ready;
    if (!exact(Read, replies[0], &ready, 1) || ready != '!')
        fail("broker handshake", 0);
}
