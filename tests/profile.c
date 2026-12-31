// Linux only. This observer never runs in the guest or its broker.
#include "../src/seat_io.h"

typedef struct {
    char *dir;
    int fd;
    u32 pid[6]; // relay, broker, up to four interpreters
} Seat;
typedef struct {
    u64 ticks, rss, pss;
    int measured, rss_ok, pss_ok;
} Sample;
enum { Rounds = 128, FolioRounds = 32 };
static int tray, kanban, inkpad, worklog;
static unsigned workers(void) {
    return kanban ? 4 : 2;
}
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
        for (unsigned j = 0; j < workers() + 2; j++)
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
// A board starts empty. After each click the destination must contain
// the card and all three other processes must paint their empty states.
static int board_ready(unsigned stage) {
    static const u32 colors[] = {0x1c4169, 0x7b451e, 0x553e75, 0x135954};
    const u32 snow = 0xf7f8f5;
    for (unsigned i = 0; i < 4; i++) {
        unsigned x = 16 + 252 * i;
        if (rgb(x + 4, 25) != colors[i] || rgb(x + 13, 90) != (stage == i ? colors[i] : snow) ||
            rgb(x + 120, 146) != (stage == i ? snow : colors[i]))
            return 0;
    }
    return 1;
}
static void board_frame(Seat *s, unsigned stage) {
    for (unsigned i = 0; i < 64; i++) {
        receive(s);
        if (board_ready(stage))
            return;
    }
    die("board did not update");
}
// Wait for both the reader's saved text and the editor's new text. The
// two probe positions distinguish the two messages from the old contents,
// including the first save. A change in just one process cannot finish it.
static int note_ready(unsigned west) {
    u32 paper = 0xffffff, ink = 0x18343a, type = 0x1f2936;
    return rgb(57, 55) == ink && rgb(561, 55) == 0x00665a && rgb(568, 289) == 0x00665a &&
           rgb(85, 199) == (west ? ink : paper) && rgb(97, 199) == (west ? paper : ink) &&
           rgb(591, 167) == (west ? type : paper) && rgb(603, 167) == (west ? paper : type);
}
static void note_frame(Seat *s, unsigned west) {
    for (unsigned i = 0; i < 64; i++) {
        receive(s);
        if (note_ready(west))
            return;
    }
    die("document save not painted in both windows");
}
static void note_open(Seat *s) {
    for (unsigned i = 0; i < 16; i++) {
        receive(s);
        if (rgb(57, 55) == 0x18343a) {
            u8 open[] = {0xd0, 2, 'O', 0};
            if (io(SendTo, s->fd, open, sizeof open) != sizeof open)
                die("launch document editor");
            break;
        }
    }
    for (unsigned i = 0; i < 32; i++) {
        receive(s);
        if (rgb(57, 55) == 0x18343a && rgb(561, 55) == 0x00665a && rgb(656, 167) == 0x1f2936)
            return;
    }
    die("document editor not ready");
}
// Both the editor's "last sent" and the newest row in the viewer must
// contain the new first character. The row's severity changes on every
// input, including across two complete turns of the sixteen-entry log.
static void log_frame(Seat *s, unsigned n, int saved) {
    unsigned rain = (n - 1 + (s != seats)) & 1;
    static const u32 bands[] = {0xd9f3e9, 0xffefd1, 0xffe2e2};
    for (unsigned frame_no = 0; frame_no < 48; frame_no++) {
        receive(s);
        if (rgb(44, 54) != 0x172f43 || rgb(503, 54) != 0x172f43 || rgb(42, 222) != 0x25579d)
            continue;
        if (!n) {
            if (rgb(480, 300) == 0xdce5ef && rgb(580, 141) == 0xf4f7fb)
                return;
        } else if (rgb(480, 300) == 0x25579d && rgb(580, 141) == bands[n % 3] &&
                   rgb(47, 293) == (rain ? 0xf4f7fb : 0x172f43) &&
                   rgb(40, 294) == (rain ? 0x172f43 : 0xf4f7fb) &&
                   rgb(640, 139) == (rain ? 0xdfeaff : 0x172f43) &&
                   rgb(637, 140) == (rain ? 0x172f43 : 0xdfeaff) &&
                   (!saved || rgb(562, 338) == 0x172f43))
            return;
    }
    die("work log update did not reach both windows");
}
static void attach(Seat *s, int first) {
    s->fd = endpoint(s->dir, 0);
    if (worklog) {
        log_frame(s, first ? 0 : FolioRounds, 0);
        return;
    }
    if (inkpad) {
        if (first)
            note_open(s);
        else
            note_frame(s, s != seats);
        return;
    }
    if (kanban) {
        board_frame(s, first ? 4 : 2);
        return;
    }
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
        char state[256], inbox[256], editor[256];
        char *argv[32] = {"build/seat", "--notify"};
        unsigned n = 2;
        if (worklog) {
            argv[n++] = "--workspace";
            argv[n++] = "--interactive";
            argv[n++] = "--process-args";
            argv[n++] = "1";
            argv[n++] = "1";
            argv[n++] = "--process-args";
            argv[n++] = "2";
            argv[n++] = "2";
            argv[n++] = "--state-scope";
            argv[n++] = s == seats ? "profile/east" : "profile/west";
            if (length(dir) + sizeof "/log.ibs" > sizeof state)
                die("state path");
            append(append(state, dir), "/log.ibs");
        } else if (kanban) {
            static char ids[][2] = {"1", "2", "3", "4"};
            argv[n++] = "--workspace";
            argv[n++] = "--interactive";
            argv[n++] = "--extra-window";
            argv[n++] = "tests/kanban/x86_64.exe";
            argv[n++] = "--extra-window";
            argv[n++] = "tests/kanban/aarch64.exe";
            for (unsigned i = 0; i < 4; i++) {
                argv[n++] = "--process-args";
                argv[n++] = ids[i];
                argv[n++] = ids[i];
            }
            if (length(dir) + sizeof "/work.ibs" > sizeof state)
                die("state path");
            append(append(state, dir), "/work.ibs");
        } else if (inkpad) {
            argv[n++] = "--workspace";
            argv[n++] = "--interactive";
            argv[n++] = "--installed";
            argv[n++] = "--defer-child";
            argv[n++] = "--state-scope";
            argv[n++] = s == seats ? "profile/east" : "profile/west";
            if (length(dir) + sizeof "/Note Pad.exe" > sizeof state)
                die("state path");
            append(append(state, dir), "/notes.ibs");
            append(append(inbox, dir), "/Inbox.exe");
            append(append(editor, dir), "/Note Pad.exe");
        } else if (tray) {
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
            argv[n++] =
                worklog  ? (s == seats ? "tests/worklog/x86_64.exe" : "tests/worklog/aarch64.exe")
                : inkpad ? inbox
                : kanban ? "tests/kanban/x86_64.exe"
                : tray   ? "tests/tray/x86_64.exe"
                         : "tests/folio/x86_64.exe";
            argv[n++] =
                worklog  ? (s == seats ? "tests/worklog/aarch64.exe" : "tests/worklog/x86_64.exe")
                : inkpad ? editor
                : kanban ? "tests/kanban/aarch64.exe"
                : tray   ? "tests/tray/aarch64.exe"
                         : "tests/folio/aarch64.exe";
            argv[n++] = "fonts/IB16.ibf";
            if (tray || kanban || inkpad || worklog) {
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
        p = append(p, worklog  ? "worklog-"
                      : inkpad ? "inkpad-"
                      : kanban ? "kanban-"
                      : tray   ? "tray-"
                               : "folio-");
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
// One latency covers Ctrl+A, eight UTF-16 units, Ctrl+S, the write and
// the return IPC to the list. Alternate messages to require actual changes.
static void note_activity(void) {
    static const unsigned short messages[][9] = {u"駅前で十時に集合", u"会議は十時に変更"};
    u64 times[2 * FolioRounds];
    Sample before = sample(0);
    u64 t = time_ns();
    for (unsigned i = 0; i < FolioRounds; i++) {
        u64 start[2];
        for (unsigned j = 0; j < count; j++) {
            u8 batch[40] = {0xd0, 2, 'A', 0, [36] = 0xd0, 2, 'S', 0};
            const unsigned short *text = messages[(i + j + 1) & 1];
            for (unsigned k = 0; k < 8; k++) {
                batch[4 + k * 4] = 0xc0;
                batch[6 + k * 4] = (u8)text[k];
                batch[7 + k * 4] = (u8)(text[k] >> 8);
            }
            start[j] = time_ns();
            if (io(SendTo, seats[j].fd, batch, sizeof batch) != sizeof batch)
                die("edit document");
        }
        for (unsigned k = 0; k < count; k++) {
            unsigned j = (i + k) % count;
            note_frame(seats + j, (i + j + 1) & 1);
            times[i * count + j] = time_ns() - start[j];
        }
    }
    u64 elapsed = time_ns() - t;
    report("interactive", elapsed, before, sample(1), times, count * FolioRounds);
}
static void board_activity(void) {
    // Focus the first entry, commit 文, then press Enter before sampling.
    u8 add[] = {128, 66, 78, 9, 128, 67, 78, 9, 192, 0, 0x87, 0x65, 0, 13};
    for (unsigned j = 0; j < count; j++) {
        if (io(SendTo, seats[j].fd, add, sizeof add) != sizeof add)
            die("board input");
        board_frame(seats + j, 0);
    }
    static const u8 route[] = {0, 1, 2, 3, 2, 1};
    u64 times[2 * FolioRounds];
    Sample before = sample(0);
    u64 t = time_ns();
    for (unsigned i = 0; i < FolioRounds; i++) {
        unsigned from = route[i % sizeof route], to = route[(i + 1) % sizeof route];
        unsigned x = 16 + 252 * from + (from < to ? 90 : 33);
        u8 tile = 128 + (x >> 9), flags = (x & 256 ? 16 : 0) | 64;
        u8 click[] = {tile, flags | 2, x, 48, tile, flags | 3, x, 48};
        u64 start[2];
        for (unsigned j = 0; j < count; j++) {
            start[j] = time_ns();
            if (io(SendTo, seats[j].fd, click, sizeof click) != sizeof click)
                die("board click");
        }
        for (unsigned k = 0; k < count; k++) {
            unsigned j = (i + k) % count;
            board_frame(seats + j, to);
            times[i * count + j] = time_ns() - start[j];
        }
    }
    u64 elapsed = time_ns() - t;
    report("interactive", elapsed, before, sample(1), times, count * FolioRounds);
}
// Measure F2, eight UTF-16 code units and Enter through the event-log
// reader's repaint. Each session starts with a different string.
static void log_activity(void) {
    static const unsigned short messages[][9] = {u"東京行きの準備中", u"雨のため予定変更"};
    u64 times[2 * FolioRounds];
    Sample before = sample(0);
    u64 t = time_ns();
    for (unsigned i = 0; i < FolioRounds; i++) {
        u64 start[2];
        for (unsigned j = 0; j < count; j++) {
            u8 batch[36] = {0, 113, [34] = 0, 13};
            const unsigned short *text = messages[(i + j) & 1];
            for (unsigned k = 0; k < 8; k++) {
                batch[2 + k * 4] = 0xc0;
                batch[4 + k * 4] = (u8)text[k];
                batch[5 + k * 4] = (u8)(text[k] >> 8);
            }
            start[j] = time_ns();
            if (io(SendTo, seats[j].fd, batch, sizeof batch) != sizeof batch)
                die("append work log entry");
        }
        for (unsigned k = 0; k < count; k++) {
            unsigned j = (i + k) % count;
            log_frame(seats + j, i + 1, 0);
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
    kanban = a[0] > 1 && equal((char *)a[2], "--kanban");
    inkpad = a[0] > 1 && equal((char *)a[2], "--inkpad");
    worklog = a[0] > 1 && equal((char *)a[2], "--worklog");
    wide_screen =
        worklog || inkpad || kanban || tray || (a[0] > 1 && equal((char *)a[2], "--folio"));
    if (a[0] < 2 + wide_screen || a[0] > 3 + wide_screen)
        die("profile [--folio|--tray|--kanban|--inkpad|--worklog] DIR [DIR]");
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
        children(pids[1], pids + 2, workers());
    }
    report("startup", elapsed, (Sample){0}, sample(1), 0, 0);
    idle("connected");
    if (worklog)
        log_activity();
    else if (inkpad)
        note_activity();
    else if (kanban)
        board_activity();
    else if (tray)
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
        if (worklog) {
            // Click Save at (539,308) after the reconnect measurement.
            u8 save[] = {129, 66, 27, 52, 129, 67, 27, 52};
            if (io(SendTo, s->fd, save, sizeof save) != sizeof save)
                die("save work log");
            log_frame(s, FolioRounds, 1);
        }
        send_key(s, 0, 27);
        if (!tray && !kanban && !inkpad && !worklog)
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
