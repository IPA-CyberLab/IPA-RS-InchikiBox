// Local, same-UID display relay for the test desktop. The guest and its
// broker never own the listener. Transport beyond this endpoint is external.
#include "seat_io.h"
#include "harden.h"
#include "localsockets.h"
#include "input.h"
#include "seatinput.h"
#include "utf8.h"
#include "rows.h"
#include "restore.h"
#include "imagecount.h"
#include "volumesize.h"
#include "statescope.h"
static u8 *latest, *incoming, *sending;
static char *state_file, *volume_kib, *package_mib, *scope;
static char *service_package;
static int pnp_display;
static int interactive, installed, workspace, defer_child, application_child;
static char *dll_files[ClientLimit][LibraryLimit];
static char *image_dirs[ClientLimit];
static unsigned dll_count[ClientLimit];
static int allow_dynamic;
static char *extra[ClientLimit - 2], *suffix[ClientLimit];
static unsigned extra_count;
_Static_assert(ClientLimit == 4, "single-digit launch indices");
static _Noreturn void path_close_error(void) {
    die("close private directory");
}
#include "privatefd.h"
// Require the named mount and the open descriptor to denote the same
// direct object. Keep using the descriptor after this check.
static int direct_mount(int fd, const char *path, u32 kind) {
    u32 named[64], opened[64];
    unsigned mode = Audit == 0xc000003e ? 6 : 4;
    int stat_at = Audit == 0xc000003e ? 262 : 79;
    if (fd < 3 || !*path || path[length(path) - 1] == '/' ||
        sys(stat_at, -100, (long)path, (long)named, 0x100, 0) || call(StatFd, fd, opened, 0) ||
        (named[mode] & 0170000) != kind || (opened[mode] & 0170000) != kind)
        return 0;
    for (unsigned i = 0; i < 4; i++)
        if (opened[i] != named[i])
            return 0;
    return 1;
}
// Called by a trusted init container on its own emptyDir. Operate only on
// the subdirectory we just created. Do not repair an existing socket path.
static int prepare_directory(const char *path) {
    enum { MkdirAt = Audit == 0xc000003e ? 258 : 34, ChmodFd = Audit == 0xc000003e ? 91 : 52 };
    int flags = Directory | Cloexec | NoFollow;
    int base = open_private_fd(path, flags);
    if (!direct_mount(base, path, 0040000) || call(MkdirAt, base, "private", 0700))
        die("need a new private directory under the volume");
    int fd = call(OpenAt, base, "private", flags);
    u32 st[64];
    unsigned mode = Audit == 0xc000003e ? 6 : 4, uid = Audit == 0xc000003e ? 7 : 6;
    // A parent mounted with fsGroup can pass on its setgid bit.
    if (fd < 3 || call(StatFd, fd, st, 0) || st[uid] != call(GetEuid, 0, 0, 0) ||
        (st[mode] & 0175777) != 0040700 || call(ChmodFd, fd, 0700, 0) || call(StatFd, fd, st, 0) ||
        (st[mode] & 0177777) != 0040700)
        die("unsafe private directory");
    return fd;
}
#include "seatmedia.h"
static long start(char **args, int *keys, int *pixels) {
    int in[2], out[2];
    if (call(Pipe2, in, Cloexec, 0) || call(Pipe2, out, Cloexec, 0))
        die("pipes");
    long owner = call(HostPid, 0, 0, 0);
    long pid = call(Clone, 17, 0, 0);
    if (pid < 0)
        die("clone");
    if (!pid) {
        bound = -1;
        // Some hosts charge the whole initial stack to RLIMIT_AS at exec.
        // Four installed windows with a 1 MiB volume also need this
        // bound at 384 lines. It applies to the child of seat only.
        if (!cap_resource(3, 2ul << 20))
            die("desktop stack limit");
        if (!bind_parent(owner))
            die("desktop parent");
        if (call(Dup3, in[0], 0, 0) || call(Dup3, out[1], 1, 0) != 1)
            die("desktop stdio");
        // Fixed options plus one path and up to 2 + LibraryLimit triples
        // per client. Include the terminator and never invoke a shell.
        char *argv[20 + (1 + 3 * (2 + LibraryLimit)) * ClientLimit] = {args[0]};
        unsigned at = 1;
        if (volume_kib) {
            argv[at++] = "--volume-kib";
            argv[at++] = volume_kib;
        }
        if (package_mib) {
            argv[at++] = "--package-mib";
            argv[at++] = package_mib;
        }
        if (scope) {
            argv[at++] = "--state-scope";
            argv[at++] = scope;
        }
        if (interactive)
            argv[at++] = "--seat-events";
        if (state_file) {
            argv[at++] = "--state";
            argv[at++] = state_file;
        }
        if (args[3]) {
            argv[at++] = "--font";
            argv[at++] = args[3];
        }
        static char ids[ClientLimit][2] = {"1", "2", "3", "4"};
        for (unsigned slot = 0; slot < 2 + extra_count; slot++) {
            if (image_dirs[slot]) {
                argv[at++] = "--process-image-dir";
                argv[at++] = ids[slot];
                argv[at++] = image_dirs[slot];
            }
            for (unsigned i = 0; i < dll_count[slot]; i++) {
                argv[at++] = "--process-dll";
                argv[at++] = ids[slot];
                argv[at++] = dll_files[slot][i];
            }
            if (suffix[slot]) {
                argv[at++] = "--process-args";
                argv[at++] = ids[slot];
                argv[at++] = suffix[slot];
            }
        }
        if (allow_dynamic)
            argv[at++] = "--dynamic";
        if (pnp_display)
            argv[at++] = "--pnp-device";
        if (service_package) {
            argv[at++] = "--boot-service-client";
            argv[at++] = service_package;
        }
        if (defer_child)
            argv[at++] = application_child  ? "--application-child"
                         : defer_child == 2 ? "--defer-children"
                                            : "--defer-child";
        if (installed)
            argv[at++] = "--installed";
        argv[at++] = tall_screen   ? "--workspace-720-rows"
                     : workspace   ? "--workspace-rows"
                     : wide_screen ? "--desktop-rows"
                                   : "--desktop";
        argv[at++] = args[1];
        argv[at++] = args[2];
        for (unsigned i = 0; i < extra_count; i++)
            argv[at++] = extra[i];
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
static u64 milliseconds(void) {
    long time[2];
    if (call(Clock, 1, time, 0))
        die("display clock");
    return (u64)time[0] * 1000 + time[1] / 1000000;
}
// EOF on the guest pipe can arrive between two short writes to the viewer.
// Complete the in-flight P6 before the last snapshot. Bound the whole drain,
// so a viewer that stopped reading cannot hold the relay open indefinitely.
static void finish_display(int client, unsigned offset, unsigned dirty) {
    u64 end = milliseconds() + 1000;
    const u8 *frame = sending;
    while (offset < FrameSize || dirty) {
        if (offset == FrameSize) {
            frame = latest;
            dirty = offset = 0;
        }
        u64 now = milliseconds();
        if (now >= end)
            return;
        long timeout[] = {(long)((end - now) / 1000), (long)((end - now) % 1000) * 1000000};
        PollFd output = {client, Output, 0};
        long ready = call(Poll, &output, 1, timeout);
        if (ready == -4)
            continue;
        if (ready <= 0 || !(output.ready & Output))
            return;
        long n = io(SendTo, client, frame + offset, FrameSize - offset);
        if (n == -11)
            continue;
        if (n <= 0)
            return;
        offset += n;
    }
}
static _Noreturn void relay(int listener, char **args) {
    // A local desktop uses private pipes. A remote session uses the two
    // ends supplied by a trusted administrator, with no local child.
    int keys = 1, pixels = 0, client = -1;
    long pid = args ? start(args, &keys, &pixels) : 0;
    int rows = wide_screen;
    unsigned header = !args ? UpdateHeader : rows ? RowHeader : FrameSize;
    // A lost pipe should reach die() and unlink the owned socket. Change
    // the signal mask only after starting the child.
    enum { BlockSignals = Audit == 0xc000003e ? 14 : 135 };
    u64 mask = 1u << (13 - 1);
    if (sys(BlockSignals, 0, (long)&mask, 0, sizeof mask, 0))
        die("signal mask");
    ViewerInput state = {0};
    // A detach, a capture cancellation and a replacement connection may
    // coincide in one poll cycle. Keep them together in pipe order.
    u8 outgoing[12];
    int report = args && interactive;
    unsigned queued = 0;
    unsigned fill = 0, offset = FrameSize, dirty = 0, have = 0;
    unsigned expected = header;
    u32 serial = 1;
    if (wide_screen)
        memcpy(latest, ppm_header(), PpmHeader);
    for (;;) {
        // Never mix two frames on slow readers. Keep only the most recent
        // completed frame while a previous frame is in flight.
        if (client >= 0 && dirty && offset == FrameSize) {
            memcpy(sending, latest, FrameSize);
            dirty = offset = 0;
        }
        // Keep draining display traffic even with a full input pipe. Only
        // one bounded input batch may be pending in this direction.
        PollFd p[] = {{pixels, Input, 0},
                      {report && queued && client < 0 ? -1 : listener, Input, 0},
                      {queued ? -1 : client, Input | (offset < FrameSize ? Output : 0), 0},
                      {queued ? keys : -1, Output, 0}};
        wait_io(p, 4);
        if (p[0].ready) {
            long n = io(Read, pixels, incoming + fill, expected - fill);
            if (n < 0)
                die("read desktop");
            if (!n)
                break;
            fill += n;
            if ((!args || rows) && fill == header) {
                expected = args ? row_length(incoming, serial, workspace)
                                : update_length(incoming, serial);
                if (!expected)
                    die("invalid display header");
            }
            if (fill == expected) {
                if (!args) {
                    if (!restore_frame(latest, incoming, expected, serial++))
                        die("invalid remote update");
                } else if (rows) {
                    if (!apply_rows(latest + PpmHeader, incoming, expected, serial++, workspace))
                        die("invalid display update");
                } else {
                    validate(incoming);
                    u8 *swap = latest;
                    latest = incoming;
                    incoming = swap;
                }
                have = dirty = 1;
                fill = 0;
                expected = header;
            }
        }
        int detach = p[2].ready && detach_viewer(client, p[2].ready, sending, &offset, workspace,
                                                 &state, outgoing, &queued);
        if (detach) {
            if (state.held) {
                outgoing[0] = state.last_slot;
                outgoing[1] = CancelPointer;
                outgoing[2] = outgoing[3] = 0;
                queued = 4;
            } else if (workspace) {
                // The guest may still be tracking a menu after button-up.
                outgoing[0] = SwitchRecord;
                outgoing[1] = CancelTracking;
                outgoing[2] = outgoing[3] = 0;
                queued = 4;
            }
            if (report) {
                memcpy(outgoing + queued, (u8[]){SeatRecord, RemoteDisconnect, 0, 0}, 4);
                queued += 4;
            }
            call(Close, client, 0, 0);
            client = -1;
            state = (ViewerInput){0};
            offset = FrameSize;
        }
        if (p[3].ready) {
            if (!(p[3].ready & Output) || !emit(keys, outgoing, queued))
                die("desktop input");
            queued = 0;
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
                    if (report) {
                        memcpy(outgoing + queued, (u8[]){SeatRecord, RemoteConnect, 0, 0}, 4);
                        queued += 4;
                    }
                }
            }
        }
    }
    remove_socket();
    if (client >= 0 && !fill && (offset < FrameSize || dirty))
        finish_display(client, offset, dirty);
    if (!pid) {
        if (!have || fill)
            die("missing or incomplete remote frame");
        quit(0);
    }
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
    unsigned step = wide_screen ? (focus ? 4 : 8) : (focus ? 1 : 4);
    unsigned left = focus == 2 ? Width : 0, right = focus == 1 ? Width : 2 * Width;
#define APPEND(s)                                                                                  \
    do {                                                                                           \
        memcpy(p, s, sizeof(s) - 1);                                                               \
        p += sizeof(s) - 1;                                                                        \
    } while (0)
    APPEND("\033[H\033[2J");
    for (unsigned y = step / 2; y < Height; y += step * 2) {
        for (unsigned x = left + step / 2; x < right; x += step) {
            for (unsigned half = 0; half < 2; half++) {
                const u8 *rgb = latest + PpmHeader + 3 * (x + (y + step * half) * 2 * Width);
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
    APPEND("左 0…   右 1…   直接入力 0:日本語   表示 l / r / b   閉じる 0! / 1!   切断 q\n");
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
static void terminal_text(int fd, unsigned slot, const u8 *line, unsigned length) {
    u8 batch[4 * TextBatch];
    unsigned bytes = 0;
    while (length) {
        unsigned used;
        u32 cp = decode_utf8(line, length, &used);
        if (!committed_char(cp) || bytes == sizeof batch)
            die("text requires at most 16 printable BMP characters");
        batch[bytes++] = TextRecord + slot;
        batch[bytes++] = 0;
        batch[bytes++] = cp;
        batch[bytes++] = cp >> 8;
        line += used;
        length -= used;
    }
    if (bytes && io(SendTo, fd, batch, bytes) != bytes)
        die("send text");
}
static _Noreturn void viewer(int fd, int ascii, int once, int packed_output) {
    unsigned fill = 0, nkey = 0, displayed = 0, focus = 0;
    u8 key[4];
    u8 line[TextBatch * 3];
    unsigned text = 0, length = 0;
    u32 sequence = 1;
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
                if (once == 2)
                    quit(0);
                if (packed_output) {
                    if (!sequence)
                        die("display sequence exhausted");
                    unsigned bytes =
                        encode_frame(sending, incoming, displayed ? latest : 0, sequence++);
                    if (!emit(1, sending, bytes))
                        die("remote output");
                }
                if (ascii || packed_output) {
                    u8 *swap = latest;
                    latest = incoming;
                    incoming = swap;
                }
                if (!packed_output && !(ascii ? terminal(focus) : emit(1, incoming, FrameSize)))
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
            if (!n && ((nkey && !ascii) || text))
                die("incomplete input record");
            if (!n)
                quit(0);
            if (ascii) {
                if (c == '\r' || c == '\n') {
                    if (text) {
                        terminal_text(fd, key[0], line, length);
                        length = text = 0;
                    }
                    nkey = 0;
                    continue;
                }
                if (text) {
                    if (length == sizeof line)
                        die("text too long");
                    line[length++] = c;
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
                } else if (c == ':') {
                    text = 1;
                    continue;
                } else
                    c = terminal_key(c);
            }
            key[nkey++] = c;
            if (nkey == input_size(key[0])) {
                if (!valid_layout_record(key, workspace) || io(SendTo, fd, key, nkey) != nkey)
                    die("input record");
                nkey = ascii ? 1 : 0;
            }
        }
    }
}
#include "web.h"
// tools/rdp-host supplies a clean environment and a verified, still open
// interpreter. It is resolved by execve and closed on that same exec.
static _Noreturn void rdp_host(char *mode, char *dir, char **env) {
    int cert = equal(mode, "cert");
    if (!cert && !equal(mode, "serve") && !equal(mode, "ephemeral") && !equal(mode, "ephemeral720") &&
        !equal(mode, "managed") && !equal(mode, "managed720"))
        die("RDP host mode");
    if (!prepare_process() || call(Umask, 077, 0, 0) < 0 || !local_stream(0) || !local_stream(1) ||
        !local_stream(2))
        die("RDP host protection or standard stream");
    u32 stat[64];
    if (call(StatFd, 8, stat, 0) || (stat[Audit == 0xc000003e ? 6 : 4] & 0170000) != 0100000 ||
        call(LocalFcntl, 8, 2, 1) || call(CloseRange, 3, 7, 0) || call(CloseRange, 9, ~0u, 0))
        die("RDP host descriptors");
    if (!local_sockets_only())
        die("RDP host socket policy");
    char *args[] = {"/proc/self/fd/8",
                    "--no-global-search-paths",
                    "--no-addons",
                    "--disable-proto=throw",
                    "--disallow-code-generation-from-strings",
                    "--max-old-space-size=48",
                    cert ? "rdp/certificate.cjs" : "rdp/server.cjs",
                    dir,
                    cert ? 0 : mode,
                    0};
    call(Exec, args[0], args, env);
    die("exec RDP host");
}
void boot(long *a) {
    char **argv = (char **)(a + 1);
    long argc = a[0];
    if (argc == 4 && equal(argv[1], "rdp-host"))
        rdp_host(argv[2], argv[3], argv + argc + 1);
    discard_host_environment((u64 *)a);
    if (argc == 5 && equal(argv[1], "prepare-msi"))
        prepare_msi(argv[2], argv[3], argv[4]);
    int notify = 0;
    while (argc > 1) {
        if (!wide_screen && equal(argv[1], "--wide"))
            wide_screen = 1;
        else if (!wide_screen && equal(argv[1], "--workspace"))
            workspace = wide_screen = 1;
        else if (!wide_screen && equal(argv[1], "--workspace-720"))
            tall_screen = workspace = wide_screen = 1;
        else if (!pnp_display && equal(argv[1], "--pnp-device"))
            pnp_display = 1;
        else if (!defer_child && equal(argv[1], "--application-child"))
            application_child = defer_child = 1;
        else if (!defer_child && equal(argv[1], "--defer-child"))
            defer_child = 1;
        else if (!defer_child && equal(argv[1], "--defer-children"))
            defer_child = 2;
        else if (!notify && equal(argv[1], "--notify"))
            notify = 1;
        else if (!installed && equal(argv[1], "--installed"))
            installed = 1;
        else if (!allow_dynamic && equal(argv[1], "--dynamic"))
            allow_dynamic = 1;
        else if (argc > 2 && equal(argv[1], "--state-scope")) {
            if (scope || !valid_scope(argv[2]))
                die("expected state scope TENANT/SESSION");
            scope = argv[2];
            argc--;
            argv++;
        } else if (argc > 2 && equal(argv[1], "--boot-service-client")) {
            if (service_package || length(argv[2]) != 38)
                die("expected one service client package GUID");
            service_package = argv[2];
            argc--;
            argv++;
        } else if (argc > 2 && equal(argv[1], "--package-mib")) {
            if (package_mib || !archive_option(argv[2]))
                die("invalid package capacity");
            package_mib = argv[2];
            argc--;
            argv++;
        } else if (argc > 2 && equal(argv[1], "--volume-kib")) {
            if (volume_kib || !volume_size_option(argv[2]))
                die("invalid volume size");
            volume_kib = argv[2];
            argc--;
            argv++;
        } else if (argc > 2 && equal(argv[1], "--extra-window")) {
            if (extra_count == ClientLimit - 2)
                die("workspace process limit");
            extra[extra_count++] = argv[2];
            argc--;
            argv++;
        } else if (argc > 3 && equal(argv[1], "--process-args")) {
            unsigned i = argv[2][0] - '1';
            if (i >= ClientLimit || argv[2][1] || suffix[i])
                die("invalid or repeated process argument index");
            suffix[i] = argv[3];
            argc -= 2;
            argv += 2;
        } else if ((argc > 2 &&
                    (equal(argv[1], "--image-dir") || equal(argv[1], "--peer-image-dir") ||
                     equal(argv[1], "--dll") || equal(argv[1], "--peer-dll"))) ||
                   (argc > 3 &&
                    (equal(argv[1], "--process-image-dir") || equal(argv[1], "--process-dll")))) {
            int indexed = equal(argv[1], "--process-dll") || equal(argv[1], "--process-image-dir");
            unsigned slot =
                indexed ? argv[2][0] - '1'
                        : equal(argv[1], "--peer-image-dir") || equal(argv[1], "--peer-dll");
            if (slot >= ClientLimit || (indexed && argv[2][1]))
                die("invalid process image index");
            char *value = argv[2 + indexed];
            if (equal(argv[1], "--dll") || equal(argv[1], "--peer-dll") ||
                equal(argv[1], "--process-dll")) {
                if (dll_count[slot] == LibraryLimit)
                    die("DLL limit per process");
                dll_files[slot][dll_count[slot]++] = value;
            } else {
                if (image_dirs[slot])
                    die("duplicate image directory");
                image_dirs[slot] = value;
            }
            argc -= 1 + indexed;
            argv += 1 + indexed;
        } else if (!interactive && equal(argv[1], "--interactive"))
            interactive = 1;
        else
            break;
        argc--;
        argv++;
    }
    long passed = argc;
    if ((argc == 8 || argc == 9) && equal(argv[1], "serve") && equal(argv[argc - 2], "--state")) {
        state_file = argv[argc - 1];
        argc -= 2;
        argv[argc] = 0;
    }
    int serve = (argc == 6 || argc == 7) && equal(argv[1], "serve");
    int ascii = passed == 3 && equal(argv[1], "terminal");
    int once =
        passed == 3 && equal(argv[1], "ready") ? 2 : passed == 3 && equal(argv[1], "snapshot");
    int prepare = passed == 3 && !wide_screen && equal(argv[1], "prepare");
    int browser = !tall_screen && passed == 4 && equal(argv[1], "web");
    int remote = passed == 3 && equal(argv[1], "import");
    int packed_output = passed == 3 && equal(argv[1], "export");
    int attach = passed == 3 && equal(argv[1], "attach");
    unsigned libraries = 0;
    if (pnp_display &&
        (!serve || !workspace || (state_file && !scope) || service_package || defer_child ||
         installed || extra_count || suffix[1] || image_dirs[1] || dll_count[1]))
        die("PnP desktop needs an application, a driver and optional scoped storage");
    if (service_package && (!serve || !workspace || tall_screen || !scope || !state_file ||
                            !package_mib || defer_child || installed || extra_count || suffix[1] ||
                            !image_dirs[0] || !image_dirs[1] || dll_count[0] || dll_count[1]))
        die("service desktop needs a scoped package and two approved EXEs");
    if ((application_child || service_package) != !!package_mib ||
        (application_child && (installed || !scope || !state_file)))
        die("--application-child needs a scoped package and one approved executable");
    if (defer_child == 1 && (!workspace || !serve || extra_count || suffix[1]))
        die("--defer-child needs a served pair and parent-supplied child arguments");
    if (defer_child == 2 &&
        (!workspace || !serve || !extra_count || suffix[1] || suffix[2] || suffix[3]))
        die("--defer-children needs two or three peers and parent-supplied child arguments");
    if (extra_count && (!workspace || !serve))
        die("extra windows require a served workspace");
    for (unsigned i = 0; i < ClientLimit; i++)
        if (suffix[i] && (!serve || i >= 2 + extra_count))
            die("argument index has no process");
    for (unsigned i = 0; i < ClientLimit; ++i) {
        if ((image_dirs[i] || dll_count[i]) && (!serve || i >= 2 + extra_count))
            die("no process for image options");
        libraries += dll_count[i];
        int on_disk = installed || service_package || (application_child && i == 1);
        if ((image_dirs[i] && !on_disk) || (on_disk && dll_count[i] && !image_dirs[i]))
            die("installed DLLs require an image directory for their process");
    }
    if (((installed || scope) && (!serve || !state_file)) || (allow_dynamic && !libraries) ||
        (!serve && (notify || interactive || libraries || volume_kib)) ||
        !(prepare || serve || browser || ascii || once || attach || remote || packed_output))
        die("usage: seat [--wide|--workspace|--workspace-720 "
            "[--defer-child|--defer-children|--application-child --package-mib N|"
            "--boot-service-client GUID --package-mib N|--pnp-device]] "
            "[--notify] "
            "[--interactive] "
            "[--volume-kib N] "
            "[--state-scope TENANT/SESSION] [--installed] "
            "[--extra-window FILE ...] [--process-args INDEX TEXT] "
            "[--image-dir NAME] [--peer-image-dir NAME] "
            "[--process-image-dir INDEX NAME] [--process-dll INDEX FILE ...] "
            "[--dll FILE ...] [--peer-dll FILE ...] [--dynamic] serve DIR "
            "./inchiki "
            "LEFT.exe "
            "RIGHT.exe [font.ibf] "
            "[--state FILE] "
            "| seat [--wide|--workspace|--workspace-720] "
            "terminal|ready|snapshot|attach|import|export "
            "DIR | seat [--wide|--workspace] web DIR LOCAL_PORT | seat prepare VOLUME | seat "
            "prepare-msi FILE VOLUME SHA256");
    if (!prepare_process() || !close_extra_files() || call(Umask, 077, 0, 0) < 0)
        die("launch protection or umask");
    if (interactive && (!cap_resource(0, 30) || !cap_resource(9, 32ul << 20)))
        die("interactive relay limits");
    if (prepare) {
        prepare_directory(argv[2]);
        quit(0);
    }
    // In web mode, the previous frame and encoded packet are only touched
    // when the client requests a compressed stream.
    unsigned count = serve || browser || remote || packed_output ? 3 : ascii ? 2 : 1;
    unsigned input_bytes =
        serve && wide_screen ? (workspace ? ActiveScreenLimit : RowLimit) : FrameSize;
    long base = sys(Map, 0, input_bytes + (count - 1) * FrameSize, 3, 0x22, -1);
    if (base <= 0)
        die("frame allocation");
    incoming = (u8 *)base;
    if (count > 1)
        latest = incoming + input_bytes;
    if (count == 3)
        sending = latest + FrameSize;
    if (browser)
        web(argv[2], argv[3]);
    int fd = endpoint(argv[2], serve || remote);
    // The path is visible before listen. Announce only after listen succeeds.
    if (notify && !emit(1, "R\n", 2))
        die("listen notification");
    if (serve)
        relay(fd, argv + 3);
    if (remote)
        relay(fd, 0);
    viewer(fd, ascii, once, packed_output);
}
