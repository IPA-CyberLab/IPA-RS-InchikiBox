// Virtual test services only. Hold a reported pending state until the
// controller has observed it. No polling or timing assumption in the handler.
#include "../services/winsvc.h"
typedef struct {
    H status, signal;
    D slot;
    Status current;
} Job;
static Job jobs[2];
static D dispatcher;
static void report(Job *j, D state) {
    D pending = state == 3 || state == 5 || state == 6;
    j->current.state = state;
    j->current.accepted = state < 4 ? 0 : state == 4 || state == 7 ? (j->slot ? 1 : 3) : 1;
    j->current.checkpoint = pending ? 7 : 0;
    j->current.hint = pending ? 3000 : 0;
    CHECK(SetServiceStatus(j->status, &j->current), 51);
}
static D control(D code, D kind, H data, H ctx) {
    Job *j = ctx;
    CHECK(GetCurrentThreadId() == dispatcher && !kind && !data && j == jobs + j->slot, 52);
    D state = j->current.state;
    if (code == 4) {
        mark(j->slot ? 'B' : 'I');
        return 0;
    }
    if (code == 1) {
        CHECK(state == 4 || state == 7, 53);
        mark(j->slot ? 'b' : 's');
        report(j, 3);
        CHECK(SetEvent(j->signal), 54);
        return 0;
    }
    CHECK(!j->slot, 55);
    if (code == 2 && state == 4) {
        mark('P');
        report(j, 6);
    } else if (code == 3 && state == 7) {
        mark('C');
        report(j, 5);
    } else
        return 1052;
    return 0;
}
static void run(D n, W **v) {
    CHECK(n == 1 && !v[1] && v[0][0] == 'S' && !v[0][2], 56);
    D which = v[0][1] - '0';
    CHECK(which < Entries && GetCurrentThreadId() != dispatcher, 57);
    Job *j = jobs + which;
    j->slot = which;
    j->signal = CreateEventW(0, 0, 0, which ? 0 : L"InchikiPauseGate");
    j->status = RegisterServiceCtrlHandlerExW(v[0], control, j);
    CHECK(j->signal && j->status, 58);
    j->current.type = Entries == 1 ? 16 : 32;
    j->current.state = 7;
    CHECK(!SetServiceStatus(j->status, &j->current) && GetLastError() == 87, 59);
    j->current.state = 4;
    j->current.accepted = 8;
    CHECK(!SetServiceStatus(j->status, &j->current) && GetLastError() == 87, 60);
    mark(which ? 'A' : 'R');
    report(j, 4);
    for (;;) {
        CHECK(!WaitForSingleObject(j->signal, 8000), 61);
        if (j->current.state == 3)
            break;
        CHECK(!which && (j->current.state == 6 || j->current.state == 5), 62);
        D paused = j->current.state == 6;
        mark(paused ? 'p' : 'c');
        report(j, paused ? 7 : 4);
    }
    CHECK(CloseHandle(j->signal), 63);
    report(j, 1);
}
void start(void) {
    dispatcher = GetCurrentThreadId();
    Dispatch entries[Entries + 1] = {{L"S0", run}};
    if (Entries == 2)
        entries[1] = (Dispatch){L"S1", run};
    CHECK(StartServiceCtrlDispatcherW(entries), 64);
    for (D i = 0; i < Entries; i++)
        CHECK(jobs[i].current.state == 1, 65);
    mark('X');
    ExitProcess(0);
}
