// Local, same-UID display relay for the test desktop. The guest and its
// broker never own the listener. Transport beyond this endpoint is external.
#include "seat_io.h"
static u8 latest[FrameSize], incoming[FrameSize], sending[FrameSize];
static char *state_file;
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
        char *argv[9] = {args[0]};
        unsigned at = 1;
        if (state_file) {
            argv[at++] = "--state";
            argv[at++] = state_file;
        }
        if (args[3]) {
            argv[at++] = "--font";
            argv[at++] = args[3];
        }
        argv[at++] = "--desktop";
        argv[at++] = args[1];
        argv[at] = args[2];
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
// The client emits only its own ANSI escapes, never text from the display.
static unsigned decimal(char *b, u8 c) {
    unsigned n = 0;
    if (c >= 100)
        b[n++] = '0' + c / 100;
    if (c >= 10)
        b[n++] = '0' + c / 10 % 10;
    b[n++] = '0' + c % 10;
    return n;
}
static int terminal(unsigned focus) {
    // At most 160 cells of two 19-byte colors and a 3-byte half block per row.
    char output[8192];
    char *p = output;
    unsigned step = focus ? 1 : 4;
    unsigned left = focus == 2 ? 160 : 0, right = focus == 1 ? 160 : 320;
#define APPEND(s)                                                                                  \
    do {                                                                                           \
        memcpy(p, s, sizeof(s) - 1);                                                               \
        p += sizeof(s) - 1;                                                                        \
    } while (0)
    APPEND("\033[H\033[2J");
    for (unsigned y = step / 2; y < 96; y += step * 2) {
        for (unsigned x = left + step / 2; x < right; x += step) {
            for (unsigned half = 0; half < 2; half++) {
                const u8 *rgb = latest + 14 + 3 * (x + (y + step * half) * 320);
                if (x >= left + step) {
                    const u8 *prev = rgb - 3 * step;
                    if (rgb[0] == prev[0] && rgb[1] == prev[1] && rgb[2] == prev[2])
                        continue;
                }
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
        if (!emit(1, output, p - output))
            return 0;
        p = output;
    }
    APPEND("左 0…   右 1…   表示 l / r / b   閉じる 0! / 1!   切断 q\n");
#undef APPEND
    return emit(1, output, p - output);
}
static u8 terminal_key(u8 c) {
    if (c >= 'a' && c <= 'z')
        return c - 32;
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ')
        return c;
    static const char chars[] = "!/<@#$%^&*-,.";
    static const u8 keys[] = {27,   13,   8,    0x71, 0x72, 0x73, 0x74,
                              0x75, 0x76, 0x77, 0xbd, 0xbc, 0xbe};
    _Static_assert(sizeof chars == sizeof keys + 1, "terminal key map");
    for (unsigned i = 0; i < sizeof keys; i++)
        if (c == chars[i])
            return keys[i];
    die("unsupported terminal key");
}
static _Noreturn void viewer(int fd, int ascii, int once) {
    unsigned fill = 0, nkey = 0, displayed = 0, focus = 0;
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
                if (ascii)
                    memcpy(latest, incoming, FrameSize);
                if (!(ascii ? terminal(focus) : emit(1, incoming, FrameSize)))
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
                    if (c == 'l' || c == 'r' || c == 'b') {
                        focus = c == 'l' ? 1 : c == 'r' ? 2 : 0;
                        if (displayed && !terminal(focus))
                            die("output");
                        continue;
                    }
                    if (c != '0' && c != '1')
                        die("use 0 or 1 then a key");
                    c -= '0';
                } else
                    c = terminal_key(c);
            }
            key[nkey++] = c;
            if (nkey == 2) {
                if (key[0] > 1 || !key[1] || io(SendTo, fd, key, 2) != 2)
                    die("key");
                nkey = ascii ? 1 : 0;
            }
        }
    }
}
void boot(long *a) {
    char **argv = (char **)(a + 1);
    long argc = a[0];
    if ((argc == 8 || argc == 9) && equal(argv[1], "serve") && equal(argv[argc - 2], "--state")) {
        state_file = argv[argc - 1];
        argc -= 2;
        argv[argc] = 0;
    }
    int serve = (argc == 6 || argc == 7) && equal(argv[1], "serve");
    int ascii = a[0] == 3 && equal(argv[1], "terminal");
    int once = a[0] == 3 && equal(argv[1], "snapshot");
    if (!serve && !ascii && !once && !(a[0] == 3 && equal(argv[1], "attach")))
        die("usage: seat serve DIR ./inchiki LEFT.exe RIGHT.exe [font.ibf] [--state FILE] | seat "
            "terminal|snapshot|attach "
            "DIR");
    if (call(Prctl, 38, 1, 0) || call(Umask, 077, 0, 0) < 0)
        die("no_new_privs or umask");
    int fd = endpoint(argv[2], serve);
    if (serve)
        relay(fd, argv + 3);
    viewer(fd, ascii, once);
}
