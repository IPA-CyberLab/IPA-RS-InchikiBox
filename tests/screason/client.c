// Only the controller for the test services in the virtual SCM. The
// System event identifier and payload below are specific to InchikiBox.
#include "../services/winsvc.h"
typedef unsigned char B;
typedef struct {
    D reason, pad;
    const void *comment;
    Process process;
    D tail;
} Reason;
_Static_assert(sizeof(Reason) == 56 && __builtin_offsetof(Reason, process) == 16,
               "Windows 64-bit reason");
API W *GetCommandLineW(void);
API int ControlServiceExW(H, D, D, void *);
API int ControlServiceExA(H, D, D, void *);
API H OpenEventLogW(const W *, const W *);
API int ReadEventLogW(H, D, D, void *, D, D *, D *);
API int GetNumberOfEventLogRecords(H, D *);
API int CloseEventLog(H);
static H manager, logbook;
static D total, pid, type;
static W limit[129];
static B bytes[640] __attribute__((aligned(8)));
enum { Planned = 0x40050002, Custom = 0x20400100, Unexpected = 0x10060017 };
static void count(void) {
    D n;
    CHECK(GetNumberOfEventLogRecords(logbook, &n) && n == total, 1);
}
static D word(D offset) {
    return bytes[offset] | ((D)bytes[offset + 1] << 8) | ((D)bytes[offset + 2] << 16) |
           ((D)bytes[offset + 3] << 24);
}
static D check_text(D off, D end, const W *text) {
    do {
        CHECK(off + 2 <= end && bytes[off] == (*text & 255) && bytes[off + 1] == (*text >> 8), 2);
        off += 2;
    } while (*text++);
    return off;
}
static void check_log(D code, const W *name, const W *comment) {
    total++;
    count();
    D n, need;
    CHECK(ReadEventLogW(logbook, 5, 0, bytes, sizeof bytes, &n, &need), 3);
    CHECK(n >= 64 && word(0) == n && word(n - 4) == n && word(8) == total && word(20) == 0x60000001,
          4);
    CHECK(bytes[26] == 2 && word(48) == 4 && word(52) <= n - 8 && word(word(52)) == code, 5);
    CHECK(word(36) >= 56 && word(36) <= word(52), 6);
    check_text(56, word(36), L"InchikiBox SCM");
    D offset = check_text(word(36), word(52), name);
    CHECK(check_text(offset, word(52), comment) == word(52), 7);
}
static void guard(Reason *r) {
    CHECK(r->pad == 0x11223344 && r->tail == 0x55667788, 8);
}
static Reason params(D code, const void *comment) {
    Reason r = {.reason = code, .pad = 0x11223344, .comment = comment, .tail = 0x55667788};
    r.process.status.state = 99;
    return r;
}
static void wait_for(H service, D state) {
    Process p;
    D need;
    for (D i = 0; i < 500; i++) {
        CHECK(QueryServiceStatusEx(service, 0, &p, sizeof p, &need), 9);
        if (p.status.state == state) {
            if (state == 4 && !pid)
                pid = p.pid;
            CHECK(p.status.type == type && (state == 1 ? !p.pid : (pid && p.pid == pid)), 10);
            return;
        }
        Sleep(2);
    }
    ExitProcess(11);
}
static H launch(const W *name) {
    H h = OpenServiceW(manager, name, 0x1f4);
    CHECK(h, 12);
    Reason r = params(Planned, L"");
    CHECK(!ControlServiceExW(h, 1, 1, &r) && GetLastError() == 1062 &&
              r.process.status.state == 1 && !r.process.pid,
          13);
    guard(&r);
    count();
    CHECK(StartServiceW(h, 0, 0), 14);
    wait_for(h, 4);
    // Both members must be ignored unless the command is STOP.
    r = params(~0u, (H)1);
    CHECK(ControlServiceExA(h, 4, 1, &r) && r.process.status.state == 4 && r.process.pid == pid &&
              !r.process.flags,
          15);
    CHECK(r.reason == ~0u && r.comment == (H)1, 16);
    guard(&r);
    count();
    return h;
}
static void rejected(H h) {
    const D invalid[] = {0,          0x40010000, 0x40070001, 0x40050018, 0x50010002,
                         0x20050002, 0x203f0100, 0x204000ff, 0xffffffffu};
    for (D i = 0; i < sizeof invalid / sizeof *invalid; i++) {
        Reason r = params(invalid[i], 0);
        CHECK(!ControlServiceExW(h, 1, 1, &r) && GetLastError() == 87 &&
                  r.process.status.state == 99,
              17);
        guard(&r);
    }
    Reason r = params(Planned, L"OK");
    CHECK(!ControlServiceExW(h, 1, 0, &r) && GetLastError() == 87, 18);
    CHECK(!ControlServiceExW(h, 1, 1, 0) && GetLastError() == 87, 19);
    CHECK(!ControlServiceExW(h, 127, 1, &r) && GetLastError() == 87, 20);
    for (D i = 0; i < 127; i++)
        limit[i] = L'試';
    r.comment = limit;
    CHECK(!ControlServiceExW(h, 1, 1, &r) && GetLastError() == 87 && r.process.status.state == 99,
          21);
    limit[126] = 0;
    H restricted = OpenServiceW(manager, L"S0", 4);
    CHECK(restricted && !ControlServiceExW(restricted, 1, 1, &r) && GetLastError() == 5 &&
              r.process.status.state == 99 && CloseServiceHandle(restricted),
          22);
    CHECK(!ControlServiceExW(h, 129, 1, &r) && GetLastError() == 120 &&
              r.process.status.state == 99,
          23);
    guard(&r);
    wait_for(h, 4);
    count();
}
static void stop(H h, const W *name, D reason, const W *text, const char *ansi) {
    Reason r = params(reason, ansi ? (const void *)ansi : text);
    CHECK(ansi ? ControlServiceExA(h, 1, 1, &r) : ControlServiceExW(h, 1, 1, &r), 24);
    CHECK(r.reason == reason && r.process.status.type == type && r.process.status.state == 3 &&
              r.process.status.checkpoint == 7 && !r.process.pid && !r.process.flags,
          25);
    guard(&r);
    wait_for(h, 1);
    check_log(reason, name, text ? text : L"");
    CHECK(CloseServiceHandle(h), 26);
}
void start(void) {
    const W *p = GetCommandLineW();
    while (*p && *p != ' ')
        p++;
    CHECK(*p && p[1] && !p[2], 27);
    D mode = p[1];
    type = mode == 'G' ? 32 : 16;
    manager = OpenSCManagerW(0, 0, 1);
    logbook = OpenEventLogW(0, L"System");
    CHECK(manager && logbook, 28);
    count();
    mark('T');
    H primary = launch(L"S0");
    rejected(primary);
    if (mode == 'G') {
        H other = launch(L"S1");
        Reason r = params(0, 0);
        CHECK(!ControlServiceExA(other, 2, 1, &r) && GetLastError() == 1052 &&
                  r.process.status.state == 4 && r.process.pid == pid,
              29);
        stop(other, L"S1", Unexpected, L"東京", "\x93\x8c\x8b\x9e");
    }
    if (mode == 'A')
        stop(primary, L"S0", Planned, L"東京", "\x93\x8c\x8b\x9e");
    else if (mode == 'N')
        stop(primary, L"S0", Unexpected, 0, 0);
    else if (mode == 'L')
        stop(primary, L"S0", Custom, limit, 0);
    else
        stop(primary, L"S0", Planned, L"更新 \xd83d\xde80", 0);
    CHECK(CloseEventLog(logbook) && CloseServiceHandle(manager), 30);
    ExitProcess(0);
}
