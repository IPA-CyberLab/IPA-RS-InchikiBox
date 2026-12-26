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
enum { Rounds = 128 };
static Seat seats[2];
static unsigned count;
static u64 hz;
static char data[256 * 1024];
static u8 frame[CompactFrame];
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
static u32 pixel(unsigned window) {
    const u8 *p = frame + 14 + 3 * (320 * 45 + 160 * window + 80);
    return (p[0] << 16) | (p[1] << 8) | p[2];
}
static void send_key(Seat *s, unsigned window, u8 key) {
    u8 msg[2] = {window, key};
    if (io(SendTo, s->fd, msg, 2) != 2)
        die("input");
}
static void attach(Seat *s, int first) {
    s->fd = endpoint(s->dir, 0);
    receive(s);
    if (first && (!pixel(0) || !pixel(1)))
        receive(s);
    if (pixel(0) != 0xff7a43 || pixel(1) != 0xff7a43)
        die("expected both initial frames");
}
static void launch(Seat *s, char *dir) {
    s->dir = dir;
    long pid = call(Clone, 17, 0, 0);
    if (pid < 0)
        die("spawn relay");
    if (!pid) {
        // A failed measurement must not leave a relay holding stdout open.
        if (call(Prctl, 1, 9, 0))
            die("relay parent death signal");
        char *argv[] = {"build/seat",
                        "serve",
                        dir,
                        "build/inchiki",
                        "tests/gui/x86_64-interactive.exe",
                        "tests/gui/aarch64-interactive.exe",
                        0};
        char *env[] = {0};
        call(Exec, argv[0], argv, env);
        die("exec relay");
    }
    s->pid[0] = pid;
}
static void wait_ready(Seat *s) {
    int dir = call(OpenAt, -100, s->dir, Directory | NoFollow | Cloexec);
    if (dir < 0)
        die("profile directory");
    int stat_at = Audit == 0xc000003e ? 262 : 79;
    u8 stat[256];
    for (unsigned i = 0; i < 20000; i++) {
        if (!sys(stat_at, dir, (long)addr.path, (long)stat, 0x100, 0))
            break;
        delay(100000);
    }
    call(Close, dir, 0, 0);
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
static void activity(void) {
    u64 times[2 * Rounds];
    Sample before = sample(0);
    u64 t = time_ns();
    for (unsigned i = 0; i < Rounds; i++) {
        u8 key = (i & 2) ? 'A' : 'B';
        u64 start[2];
        for (unsigned j = 0; j < count; j++) {
            start[j] = time_ns();
            send_key(&seats[j], i % 2, key);
        }
        // Wait for each changed pixel before issuing the next batch.
        // Rotate read order so one seat does not always go last.
        for (unsigned k = 0; k < count; k++) {
            unsigned j = (i + k) % count;
            receive(&seats[j]);
            if (pixel(i % 2) != (key == 'A' ? 0xff7a43 : 0x2ab1cb))
                die("response pixel");
            times[i * count + j] = time_ns() - start[j];
        }
    }
    u64 elapsed = time_ns() - t;
    report("interactive", elapsed, before, sample(1), times, count * Rounds);
}
void boot(long *a) {
    if (a[0] < 2 || a[0] > 3)
        die("profile DIR [DIR]");
    count = a[0] - 1;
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
        launch(&seats[i], (char *)a[i + 2]);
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
        send_key(s, 1, 27);
        int status = 0;
        if (call(Wait4, s->pid[0], &status, 0) != s->pid[0] || status)
            die("relay exit");
        call(Close, s->fd, 0, 0);
    }
    quit(0);
}
