#include "linux.h"
#include "bytes.h"
#if defined(__x86_64__)
enum {
    GetRandom = 318,
    Bind = 49,
    Connect = 42,
    Listen = 50,
    Accept4 = 288,
    GetSockOpt = 55,
    SendTo = 44,
    GetEuid = 107,
    Dup3 = 292,
    Exec = 59,
    Umask = 95,
    UnlinkAt = 263,
    ChdirFd = 81,
    Directory = 0x10000,
    NoFollow = 0x20000
};
#else
enum {
    GetRandom = 278,
    Bind = 200,
    Connect = 203,
    Listen = 201,
    Accept4 = 242,
    GetSockOpt = 209,
    SendTo = 206,
    GetEuid = 175,
    Dup3 = 24,
    Exec = 221,
    Umask = 166,
    UnlinkAt = 35,
    ChdirFd = 50,
    Directory = 0x4000,
    NoFollow = 0x8000
};
#endif
enum {
    Cloexec = 0x80000,
    Nonblock = 0x800,
    NoSignal = 0x4000,
    FrameSize = 14 + 320 * 96 * 3,
    Input = 1,
    Output = 4
};
typedef struct {
    int fd;
    u16 events, ready;
} PollFd;
typedef struct {
    u16 family;
    char path[108];
} Address;
static const Address addr = {1, "display"};
static const Address web_addr = {1, "web"};
static const Address *bound_addr;
static const char header[] = "P6\n320 96\n255\n";
static int bound = -1;
static void remove_socket(void) {
    if (bound >= 0)
        call(UnlinkAt, bound, bound_addr->path, 0);
    bound = -1;
}
static long io(int op, int fd, const void *buffer, u64 n) {
    long done;
    do {
        done =
            op == SendTo ? sys(SendTo, fd, (long)buffer, n, NoSignal, 0) : call(op, fd, buffer, n);
    } while (done == -4);
    return done;
}
static int emit(int fd, const void *buffer, u64 n) {
    const u8 *p = buffer;
    while (n) {
        long done = io(Write, fd, p, n);
        if (done <= 0)
            return 0;
        n -= done;
        p += done;
    }
    return 1;
}
static u64 length(const char *s) {
    u64 n = 0;
    while (s[n])
        n++;
    return n;
}
static _Noreturn void die(const char *message) {
    remove_socket();
    emit(2, "seat: ", 6);
    emit(2, message, length(message));
    emit(2, "\n", 1);
    quit(1);
}
static inline int equal(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static inline void wait_io(PollFd *p, unsigned n) {
    long r;
    do
        r = call(Poll, p, n, 0);
    while (r == -4);
    if (r < 0)
        die("ppoll");
}
static int same_uid(int fd) {
    struct {
        int pid;
        u32 uid, gid;
    } peer;
    unsigned n = sizeof peer;
    return !sys(GetSockOpt, fd, 1, 17, (long)&peer, (long)&n) && n == sizeof peer &&
           peer.uid == call(GetEuid, 0, 0, 0);
}
static int named_endpoint(const char *path, int server, const Address *name) {
    // Resolve the last component only once. Bind/connect relative to the
    // checked directory fd, restoring cwd before resolving the trusted ELF.
    int flags = Directory | Cloexec | NoFollow;
    int original = call(OpenAt, -100, ".", flags);
    int dir = call(OpenAt, -100, path, flags);
    u32 st[64], link[64];
    unsigned mode = Audit == 0xc000003e ? 6 : 4, uid = Audit == 0xc000003e ? 7 : 6;
    int stat_at = Audit == 0xc000003e ? 262 : 79;
    if (dir < 3 || original < 3 || !*path || path[length(path) - 1] == '/' ||
        sys(stat_at, -100, (long)path, (long)link, 0x100, 0) || call(StatFd, dir, st, 0) ||
        (st[mode] & 0177777) != 0040700 || (link[mode] & 0170000) != 0040000 ||
        st[uid] != call(GetEuid, 0, 0, 0))
        die("need an owned private directory (0700)");
    for (unsigned i = 0; i < 4; i++)
        if (st[i] != link[i])
            die("directory changed");
    if (call(ChdirFd, dir, 0, 0))
        die("enter directory");
    int sock = call(Socket, 1, 1 | Cloexec | (server ? Nonblock : 0), 0);
    if (sock < 3 || call(server ? Bind : Connect, sock, name, sizeof *name))
        die(server ? "cannot bind socket" : "cannot connect socket");
    if (server) {
        bound = dir;
        bound_addr = name;
        if (call(Listen, sock, 2, 0))
            die("listen");
    } else {
        if (!same_uid(sock))
            die("unexpected relay user");
        call(Close, dir, 0, 0);
    }
    if (call(ChdirFd, original, 0, 0))
        die("restore working directory");
    call(Close, original, 0, 0);
    return sock;
}
static int endpoint(const char *path, int server) {
    return named_endpoint(path, server, &addr);
}
static void validate(const u8 *frame) {
    for (unsigned i = 0; i < sizeof header - 1; i++)
        if (frame[i] != header[i])
            die("unexpected desktop frame");
}
