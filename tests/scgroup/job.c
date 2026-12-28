#include "../services/winsvc.h"
typedef struct {
    H handle, done;
    Status status;
    D id, thread;
} Entry;
static Entry jobs[4];
static D dispatcher;
static D handler(D command, D type, H data, H context) {
    Entry *e = context;
    CHECK(GetCurrentThreadId() == dispatcher && !type && !data, 50);
    CHECK(e == &jobs[e->id] && e->status.state == 4, 51);
    if (command == 4) {
        mark('A' + e->id);
        return SetServiceStatus(e->handle, &e->status) ? 0 : 52;
    }
    CHECK(command == 1, 53);
    e->status.state = 3;
    e->status.accepted = 0;
    e->status.checkpoint = 1;
    e->status.hint = 1000;
    CHECK(SetServiceStatus(e->handle, &e->status), 54);
    mark('0' + e->id);
    CHECK(SetEvent(e->done), 55);
    return 0;
}
static void serve(D count, W **argv, D slot) {
    CHECK(count == 1 && argv && argv[0] && !argv[1], 56);
    CHECK(argv[0][0] == 'S' && argv[0][1] == '0' + slot && !argv[0][2], 57);
    Entry *e = jobs + slot;
    e->id = slot;
    e->thread = GetCurrentThreadId();
    CHECK(e->thread != dispatcher, 58);
    for (D i = 0; i < 4; i++)
        CHECK(i == slot || jobs[i].thread != e->thread, 59);
    e->done = CreateEventW(0, 1, 0, 0);
    e->handle = RegisterServiceCtrlHandlerExW(argv[0], handler, e);
    CHECK(e->done && e->handle, 60);
    e->status.type = 16;
    e->status.state = 4;
    CHECK(!SetServiceStatus(e->handle, &e->status) && GetLastError() == 87, 61);
    e->status.type = 32;
    e->status.accepted = 1;
    mark('a' + slot);
    CHECK(SetServiceStatus(e->handle, &e->status), 62);
    CHECK(WaitForSingleObject(e->done, 8000) == 0 && CloseHandle(e->done), 63);
    e->status.state = 1;
    e->status.hint = e->status.checkpoint = 0;
    CHECK(SetServiceStatus(e->handle, &e->status), 64);
}
static void m0(D n, W **a) {
    serve(n, a, 0);
}
static void m1(D n, W **a) {
    serve(n, a, 1);
}
static void m2(D n, W **a) {
    serve(n, a, 2);
}
static void m3(D n, W **a) {
    serve(n, a, 3);
}
static Dispatch services[] = {{L"s2", m2}, {L"S1", m1}, {L"S0", m0}, {L"s3", m3}, {0, 0}};
void start(void) {
    dispatcher = GetCurrentThreadId();
    Dispatch bad[] = {{L"S1", m1}, {L"s1", m0}, {0, 0}};
    CHECK(!StartServiceCtrlDispatcherW(bad) && GetLastError() == 1083, 65);
    CHECK(StartServiceCtrlDispatcherW(services), 66);
    for (D i = 0; i < 4; i++)
        CHECK(jobs[i].thread && jobs[i].status.state == 1, 67);
    mark('X');
    ExitProcess(0);
}
