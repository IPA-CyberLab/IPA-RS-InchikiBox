// All service and thread handles belong to this test's private session.
#include "../services/winsvc.h"
typedef struct Notice {
    D version;
    void (*receive)(void *);
    H context;
    D error;
    Process process;
    D triggered;
    W *names;
} Notice;
typedef struct {
    D guard;
    Notice note;
    D tail;
    volatile D calls;
    D issuer;
} Mail;
_Static_assert(sizeof(Notice) == 80 && __builtin_offsetof(Notice, error) == 24 &&
                   __builtin_offsetof(Notice, triggered) == 64 &&
                   __builtin_offsetof(Notice, names) == 72,
               "SERVICE_NOTIFY_2 LLP64");
API D NotifyServiceStatusChangeW(H, D, Notice *);
API D NotifyServiceStatusChangeA(H, D, Notice *);
API D SleepEx(D, int);
API H CreateThread(H, unsigned long long, D (*)(H), H, D, D *);
API int GetExitCodeThread(H, D *);
API D SignalObjectAndWait(H, H, D, int);
API W *GetCommandLineW(void);
static H target, announced, idle;
static Mail main_box, extra, helper;
static D type, pid;
static void receive(void *buffer) {
    Notice *n = buffer;
    Mail *box = n->context;
    CHECK((box == &main_box || box == &helper || box == &extra) && n == &box->note, 31);
    CHECK(box->guard == 0x11223344 && box->tail == 0x55667788, 32);
    CHECK(n->version == 2 && n->receive == receive && box->issuer == GetCurrentThreadId(), 33);
    CHECK(!n->error && !n->names && !n->process.flags, 34);
    CHECK(++box->calls == 1, 35);
}
static Notice *prepare(Mail *m) {
    m->guard = 0x11223344;
    m->tail = 0x55667788;
    m->calls = 0;
    m->issuer = GetCurrentThreadId();
    m->note.context = m;
    m->note.receive = receive;
    m->note.version = 2;
    m->note.error = m->note.triggered = 0xffffffff;
    m->note.names = 0;
    return &m->note;
}
static void check(Mail *m, D state) {
    Process *p = &m->note.process;
    CHECK(m->calls == 1 && m->note.triggered == (1u << (state - 1)), 36);
    CHECK(p->status.type == type && p->status.state == state && !p->status.code, 37);
    if (state >= 4) {
        if (!pid)
            pid = p->pid;
        CHECK(p->pid && p->pid == pid, 38);
    } else
        CHECK(!p->pid, 39);
    D pending = state == 3 || state == 5 || state == 6;
    CHECK(p->status.checkpoint == (pending ? 7u : 0u), 40);
    if (pending)
        CHECK(p->status.hint == 3000, 41);
}
static void await(Mail *m, D state) {
    CHECK(!m->calls && !SleepEx(0, 0) && !m->calls, 42);
    CHECK(SleepEx(3000, 1) == 192, 43);
    check(m, state);
    CHECK(!SleepEx(0, 1), 44);
}
static D thread(H wait) {
    CHECK(!NotifyServiceStatusChangeW(target, 64, prepare(&helper)), 45);
    if (!wait)
        return 17; // retiring the issuing thread releases the watch
    CHECK(SignalObjectAndWait(announced, idle, 3500, 1) == 192, 46);
    check(&helper, 7);
    return 23;
}
static void join(H h, D code) {
    D result;
    CHECK(h && !WaitForSingleObject(h, 5000) && GetExitCodeThread(h, &result), 47);
    CHECK(result == code && CloseHandle(h), 48);
}
void start(void) {
    W *cmd = GetCommandLineW();
    while (*cmd && *cmd != ' ')
        ++cmd;
    CHECK(*cmd && (cmd[1] == 'G' || cmd[1] == 'S') && !cmd[2], 1);
    int group = cmd[1] == 'G';
    type = group ? 32 : 16;
    H manager = OpenSCManagerW(0, 0, 5);
    target = OpenServiceW(manager, L"S0", 0xf4);
    H denied = OpenServiceW(manager, L"S0", 16);
    H second = OpenServiceW(manager, L"S0", 4);
    H gate = CreateEventW(0, 0, 0, L"InchikiPauseGate");
    idle = CreateEventW(0, 1, 0, 0);
    announced = CreateEventW(0, 0, 0, 0);
    CHECK(manager && target && denied && second && gate && idle && announced, 2);
    Notice *n = prepare(&main_box);
    CHECK(NotifyServiceStatusChangeW(denied, 1, n) == 5, 3);
    CHECK(NotifyServiceStatusChangeW(target, 0, n) == 87 &&
              NotifyServiceStatusChangeA(target, 8, 0) == 87,
          4);
    n->version = 1;
    CHECK(NotifyServiceStatusChangeA(target, 1, n) == 87, 5);
    n->version = 2;
    CHECK(!NotifyServiceStatusChangeW(second, 8, n), 6);
    CHECK(NotifyServiceStatusChangeW(target, 8, prepare(&extra)) == 1242, 7);
    CHECK(CloseServiceHandle(second) && NotifyServiceStatusChangeW(second, 8, n) == 6, 8);
    join(CreateThread(0, 0, thread, 0, 0, 0), 17);
    CHECK(!NotifyServiceStatusChangeA(target, 1, n), 9);
    await(&main_box, 1);
    // Re-arming while still stopped must wait for the next transition.
    CHECK(!NotifyServiceStatusChangeW(target, 1 | 8, prepare(&main_box)) && !SleepEx(0, 1), 10);
    mark('N');
    CHECK(StartServiceW(target, 0, 0), 11);
    await(&main_box, 4);
    CHECK(!helper.calls && !extra.calls, 12);
    H peer = 0;
    if (group) {
        peer = OpenServiceW(manager, L"S1", 0x34);
        CHECK(peer && !NotifyServiceStatusChangeA(peer, 8, prepare(&extra)), 13);
        CHECK(StartServiceW(peer, 0, 0), 14);
        await(&extra, 4);
    }
    Status status;
    CHECK(!NotifyServiceStatusChangeW(target, 32 | 64, prepare(&main_box)), 15);
    CHECK(ControlService(target, 2, &status) && status.state == 6, 16);
    await(&main_box, 6);
    H waiter = CreateThread(0, 0, thread, idle, 0, 0);
    CHECK(waiter && !WaitForSingleObject(announced, 3000) && SetEvent(gate), 17);
    join(waiter, 23);
    CHECK(!NotifyServiceStatusChangeA(target, 16, prepare(&main_box)), 18);
    CHECK(ControlService(target, 3, &status) && status.state == 5, 19);
    CHECK(SetEvent(gate), 20);
    await(&main_box, 5);
    CHECK(!NotifyServiceStatusChangeW(target, 8, prepare(&main_box)), 21);
    await(&main_box, 4);
    mark('Q');
    if (peer) {
        CHECK(!NotifyServiceStatusChangeW(peer, 1, prepare(&extra)), 22);
        CHECK(ControlService(peer, 1, &status), 23);
        await(&extra, 1);
        CHECK(CloseServiceHandle(peer), 24);
    }
    CHECK(!NotifyServiceStatusChangeA(target, 1, prepare(&main_box)), 25);
    CHECK(ControlService(target, 1, &status), 26);
    await(&main_box, 1);
    CHECK(CloseServiceHandle(denied) && CloseServiceHandle(target) && CloseServiceHandle(manager),
          27);
    CHECK(CloseHandle(gate) && CloseHandle(idle) && CloseHandle(announced), 28);
    ExitProcess(0);
}
