// Linux only. This observer never runs in the guest or its broker.
#include "../src/seat_io.h"

typedef struct {
    char *dir;
    int fd;
    u32 pid[4]; // relay, broker, two interpreters
} Seat;
typedef struct {
    u64 ticks, rss, pss;
    int measured, rss_ok, pss_ok;
} Sample;
enum { Rounds = 128, FolioRounds = 32 };
static int tray;
static Seat seats[2];
static unsigned count;
static u64 hz;
static char data[256 * 1024];
static u8 frame[LargeFrame];
static u64 time_ns(void) {
    long ts[2];
    if (call(Clock, 1, ts, 0))
        die("clock");
    return ts[0] * 1000000000ul + ts[1];
}
static void delay(u64 ns) {
    long t[2] = {ns / 1000000000ul, ns % 1000000000ul};
    if (call(Poll, 0, 0, t))
        die("timer");
}
static char *append(char *p, const char *s) {
    while (*s)
        *p++ = *s++;
    *p = 0;
    return p;
}
static char *number(char *p, u64 x) {
    if (x >= 10)
        p = number(p, x / 10);
    *p++ = '0' + x % 10;
    *p = 0;
    return p;
}
static u64 parse(char **s) {
    while (**s == ' ' || **s == '\t')
        (*s)++;
    if (**s < '0' || **s > '9')
        die("expected decimal number");
    u64 v = 0;
    while (**s >= '0' && **s <= '9')
        v = 10 * v + *(*s)++ - '0';
    return v;
}
static int read_proc(u32 pid, const char *file) {
    char path[96], *p = number(append(path, "/proc/"), pid);
    if (!file) {
        p = number(append(p, "/task/"), pid);
        file = "/children";
    }
    append(p, file);
    int fd = call(OpenAt, -100, path, 0);
    if (fd < 0)
        return 0;
    unsigned n = 0;
    while (n < sizeof data - 1) {
        long r = io(Read, fd, data + n, sizeof data - 1 - n);
        if (r < 0) {
            n = 0;
            break;
        }
        if (!r)
            break;
        n += r;
    }
    call(Close, fd, 0, 0);
    data[n] = 0;
    return n && n < sizeof data - 1;
}
static void children(u32 pid, u32 *out, unsigned n) {
    if (!read_proc(pid, 0))
        die("missing /proc thread children");
    char *p = data;
    for (unsigned i = 0; i < n; i++)
        out[i] = parse(&p);
    while (*p == ' ' || *p == '\n')
        p++;
    if (*p)
        die("unexpected desktop process count");
}
static int starts(char *s, const char *prefix) {
    while (*prefix)
        if (*s++ != *prefix++)
            return 0;
    return 1;
}
static void usage(Sample *s, u32 pid, int memory) {
    if (!read_proc(pid, "/stat"))
        die("/proc stat");
    char *p = data;
    while (*p && *p != ')')
        p++;
    if (!*p)
        die("process name");
    p++;
    for (unsigned f = 3; f < 14; f++) {
        while (*p == ' ')
            p++;
        while (*p && *p != ' ')
            p++;
    }
    s->ticks += parse(&p);
    s->ticks += parse(&p);
    if (!memory)
        return;
    if (!read_proc(pid, "/smaps_rollup") && !read_proc(pid, "/smaps")) {
        // Non-dumpable targets may not expose smaps. VmRSS is a coarser
        // estimate and never supplies a proportional size.
        s->pss_ok = 0;
        if (read_proc(pid, "/status")) {
            p = data;
            while (*p) {
                if (starts(p, "VmRSS:")) {
                    p += 6;
                    s->rss += parse(&p);
                    return;
                }
                while (*p && *p != '\n')
                    p++;
                if (*p)
                    p++;
            }
        }
        s->rss_ok = 0;
        return;
    }
    int seen = 0;
    p = data;
    while (*p) {
        if (starts(p, "Rss:")) {
            p += 4;
            s->rss += parse(&p);
            seen |= 1;
        }
        if (starts(p, "Pss:")) {
            p += 4;
            s->pss += parse(&p);
            seen |= 2;
        }
        while (*p && *p != '\n')
            p++;
        if (*p)
            p++;
    }
    if (!(seen & 1))
        s->rss_ok = 0;
    if (!(seen & 2))
        s->pss_ok = 0;
}
static Sample sample(int memory) {
    Sample s = {.measured = 1, .rss_ok = 1, .pss_ok = 1};
    for (unsigned i = 0; i < count; i++)
        for (unsigned j = 0; j < 4; j++)
            usage(&s, seats[i].pid[j], memory);
    return s;
}
static void receive(Seat *s) {
    unsigned used = 0;
    while (used < FrameSize) {
        long n = io(Read, s->fd, frame + used, FrameSize - used);
        if (n <= 0)
            die("short desktop frame");
        used += n;
    }
    validate(frame);
}
static u32 rgb(unsigned x, unsigned y) {
    const u8 *p = frame + PpmHeader + 3 * (2 * Width * y + x);
    return (p[0] << 16) | (p[1] << 8) | p[2];
}
static u32 pixel(unsigned window) {
    return rgb(Width * window + (wide_screen ? 278 : 80), wide_screen ? 12 : 45);
}
// Inspect both title bars and the first digits of the two lists. Row one
// of the inbox alternates between 01 and 02. The archive alternates between
// an empty list and 01. A blank or partially painted frame must not count.
static int tray_ready(unsigned filed) {
    const u32 ink = 0x1f2936, white = 0xffffff;
    return rgb(25, 24) == 0x12483f && rgb(529, 24) == 0x39375c && rgb(259, 125) == white &&
           rgb(763, 125) == white && rgb(47, 123) == ink && rgb(55, 124) == (filed ? ink : white) &&
           rgb(59, 124) == (filed ? white : ink) && rgb(551, 123) == (filed ? ink : white) &&
           rgb(563, 124) == (filed ? ink : white);
}
static void tray_frame(Seat *s, unsigned filed, int selection) {
    for (unsigned i = 0; i < 32; i++) {
        receive(s);
        if (selection ? rgb(259 + 504 * filed, 125) == 0x155486 : tray_ready(filed))
            return;
    }
    die("document lists did not update");
}
static void send_key(Seat *s, unsigned window, u8 key) {
    u8 msg[2] = {window, key};
    if (io(SendTo, s->fd, msg, 2) != 2)
        die("input");
}
static void send_button(Seat *s, unsigned window, int released) {
    // Press or release New at (300,20). Each transition changes a visible
    // patch away from the label. Only one window owns the capture at a time.
    u8 msg[4] = {128 + window, released ? 0x13 : 0x12, 44, 20};
    if (io(SendTo, s->fd, msg, sizeof msg) != sizeof msg)
        die("pointer event");
}
static void attach(Seat *s, int first) {
    s->fd = endpoint(s->dir, 0);
    if (tray) {
        tray_frame(s, 0, 0);
        return;
    }
    receive(s);
    if (first && (!pixel(0) || !pixel(1)))
        receive(s);
    u32 initial = wide_screen ? 0x315669 : 0xff7a43;
    if (pixel(0) != initial || pixel(1) != initial)
        die("expected both initial frames");
}
static void launch(Seat *s, char *dir) {
    s->dir = dir;
    int ready[2];
    if (call(Pipe2, ready, Cloexec, 0) || ready[0] < 3)
        die("listen pipe");
    long pid = call(Clone, 17, 0, 0);
    if (pid < 0)
        die("spawn relay");
    if (!pid) {
        // A failed measurement must not leave a relay holding stdout open.
        if (call(Prctl, 1, 9, 0))
            die("relay parent death signal");
        if (call(Dup3, ready[1], 1, 0) != 1)
            die("listen descriptor");
        char state[256];
        char *argv[24] = {"build/seat", "--notify"};
        unsigned n = 2;
        if (tray) {
            argv[n++] = "--workspace";
            argv[n++] = "--interactive";
            argv[n++] = "--installed";
            argv[n++] = "--image-dir";
            argv[n++] = "仕分け64";
            argv[n++] = "--dll";
            argv[n++] = "tests/tray/x86_64/IBCatalog.dll";
            argv[n++] = "--peer-image-dir";
            argv[n++] = "仕分けARM";
            argv[n++] = "--peer-dll";
            argv[n++] = "tests/tray/aarch64/IBCatalog.dll";
            if (length(dir) + sizeof "/tray.ibs" > sizeof state)
                die("directory too long");
            append(append(state, dir), "/tray.ibs");
        } else if (wide_screen)
            argv[n++] = "--wide";
        argv[n++] = "serve";
        argv[n++] = dir;
        argv[n++] = "build/inchiki";
        if (wide_screen) {
            argv[n++] = tray ? "tests/tray/x86_64.exe" : "tests/folio/x86_64.exe";
            argv[n++] = tray ? "tests/tray/aarch64.exe" : "tests/folio/aarch64.exe";
            argv[n++] = "fonts/IB16.ibf";
            if (tray) {
                argv[n++] = "--state";
                argv[n++] = state;
            }
        } else {
            argv[n++] = "tests/gui/x86_64-interactive.exe";
            argv[n++] = "tests/gui/aarch64-interactive.exe";
        }
        char *env[] = {0};
        call(Exec, argv[0], argv, env);
        die("exec relay");
    }
    s->pid[0] = pid;
    call(Close, ready[1], 0, 0);
    s->fd = ready[0];
}
static void wait_ready(Seat *s) {
    u8 c = 0;
    if (io(Read, s->fd, &c, 1) != 1 || c != 'R' || io(Read, s->fd, &c, 1) != 1 || c != '\n')
        die("relay did not start listening");
    call(Close, s->fd, 0, 0);
    attach(s, 1);
}
static void report(const char *phase, u64 elapsed, Sample before, Sample after, u64 *latencies,
                   unsigned n) {
    if (n) {
        for (unsigned i = 1; i < n; i++) {
            u64 v = latencies[i];
            unsigned j = i;
            while (j && latencies[j - 1] > v) {
                latencies[j] = latencies[j - 1];
                j--;
            }
            latencies[j] = v;
        }
    }
    char row[320], *p = number(row, count);
    *p++ = '\t';
    if (wide_screen)
        p = append(p, tray ? "tray-" : "folio-");
    p = append(p, phase);
    *p++ = '\t';
    p = number(p, elapsed);
    *p++ = '\t';
    if (before.measured)
        p = number(p, after.ticks - before.ticks);
    *p++ = '\t';
    p = number(p, hz);
    *p++ = '\t';
    if (after.rss_ok)
        p = number(p, after.rss);
    *p++ = '\t';
    if (after.pss_ok)
        p = number(p, after.pss);
    *p++ = '\t';
    if (n)
        p = number(p, n);
    *p++ = '\t';
    if (n)
        p = number(p, latencies[(n - 1) / 2]);
    *p++ = '\t';
    if (n)
        p = number(p, latencies[(n * 95 + 99) / 100 - 1]);
    *p++ = '\t';
    if (n)
        p = number(p, latencies[n - 1]);
    *p++ = '\n';
    if (!emit(1, row, p - row))
        die("report output");
}
static void idle(const char *phase) {
    Sample before = sample(0);
    u64 t = time_ns();
    delay(500000000);
    u64 elapsed = time_ns() - t;
    report(phase, elapsed, before, sample(1), 0, 0);
}
// Select the first document, wait for its highlight, then time Enter
// through repaint by *both* processes. Include selection in the CPU sample.
static void tray_activity(void) {
    u64 times[2 * FolioRounds];
    Sample before = sample(0);
    u64 t = time_ns();
    for (unsigned i = 0; i < FolioRounds; i++) {
        unsigned filed = i & 1;
        u8 target = 128 + filed;
        u8 click[] = {target, 2, 100, 129, target, 3, 100, 129};
        for (unsigned j = 0; j < count; j++)
            if (io(SendTo, seats[j].fd, click, sizeof click) != sizeof click)
                die("document selection");
        for (unsigned j = 0; j < count; j++)
            tray_frame(seats + j, filed, 1);
        u64 start[2];
        for (unsigned j = 0; j < count; j++) {
            start[j] = time_ns();
            send_key(seats + j, filed, 13);
        }
        for (unsigned k = 0; k < count; k++) {
            unsigned j = (i + k) % count;
            tray_frame(seats + j, !filed, 0);
            times[i * count + j] = time_ns() - start[j];
        }
    }
    u64 elapsed = time_ns() - t;
    report("interactive", elapsed, before, sample(1), times, count * FolioRounds);
}
static void activity(void) {
    unsigned rounds = wide_screen ? FolioRounds : Rounds;
    u64 times[2 * Rounds];
    Sample before = sample(0);
    u64 t = time_ns();
    for (unsigned i = 0; i < rounds; i++) {
        u8 key = (i & 2) ? 'A' : 'B';
        unsigned pane = wide_screen ? i / 2 % 2 : i % 2;
        u32 expected =
            wide_screen ? (i & 1 ? 0x315669 : 0x192e3c) : (key == 'A' ? 0xff7a43 : 0x2ab1cb);
        u64 start[2];
        for (unsigned j = 0; j < count; j++) {
            start[j] = time_ns();
            if (wide_screen)
                send_button(&seats[j], pane, i & 1);
            else
                send_key(&seats[j], pane, key);
        }
        // Wait for each changed pixel before issuing the next batch.
        // Rotate read order so one seat does not always go last.
        for (unsigned k = 0; k < count; k++) {
            unsigned j = (i + k) % count;
            receive(&seats[j]);
            if (pixel(pane) != expected)
                die("response pixel");
            times[i * count + j] = time_ns() - start[j];
        }
    }
    u64 elapsed = time_ns() - t;
    report("interactive", elapsed, before, sample(1), times, count * rounds);
}
void boot(long *a) {
    tray = a[0] > 1 && equal((char *)a[2], "--tray");
    wide_screen = tray || (a[0] > 1 && equal((char *)a[2], "--folio"));
    if (a[0] < 2 + wide_screen || a[0] > 3 + wide_screen)
        die("profile [--folio|--tray] DIR [DIR]");
    count = a[0] - 1 - wide_screen;
    long *env = a + 2 + a[0];
    while (*env)
        env++;
    for (long *aux = env + 1; aux[0]; aux += 2)
        if (aux[0] == 17)
            hz = aux[1];
    if (!hz)
        die("AT_CLKTCK");
    u64 start = time_ns();
    for (unsigned i = 0; i < count; i++)
        launch(&seats[i], (char *)a[i + 2 + wide_screen]);
    for (unsigned i = 0; i < count; i++)
        wait_ready(&seats[i]);
    u64 elapsed = time_ns() - start;
    for (unsigned i = 0; i < count; i++) {
        u32 *pids = seats[i].pid;
        children(pids[0], pids + 1, 1);
        children(pids[1], pids + 2, 2);
    }
    report("startup", elapsed, (Sample){0}, sample(1), 0, 0);
    idle("connected");
    if (tray)
        tray_activity();
    else
        activity();
    for (unsigned i = 0; i < count; i++)
        call(Close, seats[i].fd, 0, 0);
    idle("disconnected");
    Sample before = sample(0);
    start = time_ns();
    for (unsigned i = 0; i < count; i++)
        attach(&seats[i], 0);
    elapsed = time_ns() - start;
    report("reconnect", elapsed, before, sample(1), 0, 0);
    for (unsigned i = 0; i < count; i++) {
        Seat *s = &seats[i];
        send_key(s, 0, 27);
        if (!tray)
            send_key(s, 1, 27);
        else {
            while (io(Read, s->fd, frame, sizeof frame) > 0) {
            }
        }
        int status = 0;
        if (call(Wait4, s->pid[0], &status, 0) != s->pid[0] || status)
            die("relay exit");
        call(Close, s->fd, 0, 0);
    }
    quit(0);
}
