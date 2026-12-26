// Local, same-UID display relay for the test desktop. The guest and its
// broker never own the listener. Transport beyond this endpoint is external.
#include "linux.h"
#include "bytes.h"
#if defined(__x86_64__)
enum {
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
static const char header[] = "P6\n320 96\n255\n";
static u8 latest[FrameSize], incoming[FrameSize], sending[FrameSize];
static int bound = -1;
static void remove_socket(void) {
    if (bound >= 0)
        call(UnlinkAt, bound, addr.path, 0);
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
static int equal(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static void wait_io(PollFd *p, unsigned n) {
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
static int endpoint(const char *path, int server) {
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
    if (sock < 3 || call(server ? Bind : Connect, sock, &addr, sizeof addr))
        die(server ? "cannot bind display" : "cannot connect display");
    if (server) {
        bound = dir;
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
static long start(char **args, int *keys, int *pixels) {
    int in[2], out[2];
    if (call(Pipe2, in, Cloexec, 0) || call(Pipe2, out, Cloexec, 0))
        die("pipes");
    long pid = call(Clone, 17, 0, 0);
    if (pid < 0)
        die("clone");
    if (!pid) {
        bound = -1;
        if (call(Dup3, in[0], 0, 0) || call(Dup3, out[1], 1, 0) != 1)
            die("desktop stdio");
        char *argv[] = {args[0], "--desktop", args[1], args[2], 0};
        char *env[] = {0};
        call(Exec, argv[0], argv, env);
        die("exec desktop");
    }
    call(Close, in[0], 0, 0);
    call(Close, out[1], 0, 0);
    *keys = in[1];
    *pixels = out[0];
    return pid;
}
static void validate(const u8 *frame) {
    for (unsigned i = 0; i < sizeof header - 1; i++)
        if (frame[i] != header[i])
            die("unexpected desktop frame");
}
static _Noreturn void relay(int listener, char **args) {
    int keys, pixels, client = -1;
    long pid = start(args, &keys, &pixels);
    u8 key[2];
    unsigned fill = 0, offset = FrameSize, partial = 0, dirty = 0, have = 0;
    for (;;) {
        // Never mix two frames on slow readers. Keep only the most recent
        // completed frame while a previous frame is in flight.
        if (client >= 0 && dirty && offset == FrameSize) {
            memcpy(sending, latest, FrameSize);
            dirty = offset = 0;
        }
        PollFd p[] = {{pixels, Input, 0},
                      {listener, Input, 0},
                      {client, Input | (offset < FrameSize ? Output : 0), 0}};
        wait_io(p, 3);
        if (p[0].ready) {
            long n = io(Read, pixels, incoming + fill, FrameSize - fill);
            if (n < 0)
                die("read desktop");
            if (!n)
                break;
            fill += n;
            if (fill == FrameSize) {
                validate(incoming);
                memcpy(latest, incoming, FrameSize);
                have = dirty = 1;
                fill = 0;
            }
        }
        int detach = 0;
        if (p[2].ready & Input) {
            long n = io(Read, client, key + partial, 2 - partial);
            if (n <= 0)
                detach = n != -11;
            else if ((partial += n) == 2) {
                if (key[0] > 1 || !key[1])
                    detach = 1;
                else if (!emit(keys, key, 2))
                    die("desktop input");
                partial = 0;
            }
        } else if (p[2].ready & ~Output)
            detach = 1;
        // Deliver complete key records buffered before a disconnect first.
        if (!detach && !(p[2].ready & Input) && (p[2].ready & Output)) {
            long n = io(SendTo, client, sending + offset, FrameSize - offset);
            if (n > 0)
                offset += n;
            else
                detach = n != -11;
        }
        if (detach) {
            call(Close, client, 0, 0);
            client = -1;
            partial = 0;
            offset = FrameSize;
        }
        if (p[1].ready) {
            int next = sys(Accept4, listener, 0, 0, Cloexec | Nonblock, 0);
            if (next < 0 && next != -11 && next != -4)
                die("accept");
            if (next >= 0) {
                if (client >= 0 || !same_uid(next))
                    call(Close, next, 0, 0);
                else {
                    client = next;
                    dirty = have;
                }
            }
        }
    }
    remove_socket();
    int status = 0;
    if (call(Wait4, pid, &status, 0) != pid || fill || (status & 127))
        die("desktop failed");
    quit(status >> 8);
}
// One character represents two samples spaced four pixels apart. The client
// emits only its own ANSI escapes, never untrusted text from the display.
static unsigned decimal(char *b, u8 c) {
    unsigned n = 0;
    if (c >= 100)
        b[n++] = '0' + c / 100;
    if (c >= 10)
        b[n++] = '0' + c / 10 % 10;
    b[n++] = '0' + c % 10;
    return n;
}
static int terminal(void) {
    static char output[48000];
    char *p = output;
#define APPEND(s)                                                                                  \
    do {                                                                                           \
        memcpy(p, s, sizeof(s) - 1);                                                               \
        p += sizeof(s) - 1;                                                                        \
    } while (0)
    APPEND("\033[H\033[2J");
    for (unsigned y = 2; y < 96; y += 8) {
        for (unsigned x = 2; x < 320; x += 4) {
            for (unsigned half = 0; half < 2; half++) {
                const u8 *rgb = incoming + 14 + 3 * (x + (y + 4 * half) * 320);
                if (half) {
                    APPEND("\033[48;2");
                } else {
                    APPEND("\033[38;2");
                }
                for (unsigned i = 0; i < 3; i++) {
                    *p++ = ';';
                    p += decimal(p, rgb[i]);
                }
                *p++ = 'm';
            }
            APPEND("▀");
        }
        APPEND("\033[0m\n");
    }
    APPEND("左 0A / 0B    右 1A / 1B    終了 0! / 1!    切断 q    Enter で送信\n");
#undef APPEND
    return emit(1, output, p - output);
}
static _Noreturn void viewer(int fd, int ascii, int once) {
    unsigned fill = 0, nkey = 0, displayed = 0;
    u8 key[2];
    for (;;) {
        PollFd p[] = {{fd, Input, 0}, {once ? -1 : 0, Input, 0}};
        wait_io(p, 2);
        if (p[0].ready) {
            long n = io(Read, fd, incoming + fill, FrameSize - fill);
            if (n < 0 || (!n && (!displayed || fill)))
                die("no complete frame (busy or closed)");
            if (!n)
                quit(0);
            fill += n;
            if (fill == FrameSize) {
                validate(incoming);
                if (!(ascii ? terminal() : emit(1, incoming, FrameSize)))
                    die("output");
                if (once)
                    quit(0);
                displayed = 1;
                fill = 0;
            }
        }
        if (p[1].ready) {
            u8 c = 0;
            long n = io(Read, 0, &c, 1);
            if (n < 0)
                die("input");
            if (!n)
                quit(0);
            if (ascii) {
                if (c == '\r' || c == '\n') {
                    nkey = 0;
                    continue;
                }
                if (!nkey) {
                    if (c == 'q')
                        quit(0);
                    if (c != '0' && c != '1')
                        die("use 0 or 1 then a key");
                    c -= '0';
                } else if (c == '!')
                    c = 27;
                else if (c >= 'a' && c <= 'z')
                    c -= 32;
            }
            key[nkey++] = c;
            if (nkey == 2) {
                if (key[0] > 1 || !key[1] || io(SendTo, fd, key, 2) != 2)
                    die("key");
                nkey = 0;
            }
        }
    }
}
void boot(long *a) {
    char **argv = (char **)(a + 1);
    int serve = a[0] == 6 && equal(argv[1], "serve");
    int ascii = a[0] == 3 && equal(argv[1], "terminal");
    int once = a[0] == 3 && equal(argv[1], "snapshot");
    if (!serve && !ascii && !once && !(a[0] == 3 && equal(argv[1], "attach")))
        die("usage: seat serve DIR ./inchiki LEFT.exe RIGHT.exe | seat terminal|snapshot|attach "
            "DIR");
    if (call(Prctl, 38, 1, 0) || call(Umask, 077, 0, 0) < 0)
        die("no_new_privs or umask");
    int fd = endpoint(argv[2], serve);
    if (serve)
        relay(fd, argv + 3);
    viewer(fd, ascii, once);
}
