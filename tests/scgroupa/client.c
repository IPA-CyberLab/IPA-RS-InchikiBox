// A single ANSI service table. The four handlers use A, W, ExA and ExW
// respectively. The launch order is independent of the table order.
#include "../scmaina/dispatch.h"
typedef struct {
    H service, event;
    Status report;
    D id, thread;
} Job;
static D dispatcher;
static Job jobs[4];
static void handle(Job *job, D command) {
    CHECK(dispatcher == GetCurrentThreadId() && job->report.state == 4, 11);
    if (command == 4) {
        mark('A' + job->id);
        CHECK(SetServiceStatus(job->service, &job->report), 12);
        return;
    }
    CHECK(command == 1, 13);
    job->report.state = 3;
    job->report.accepted = 0;
    job->report.checkpoint = 1;
    job->report.hint = 1000;
    CHECK(SetServiceStatus(job->service, &job->report), 14);
    mark('0' + job->id);
    CHECK(SetEvent(job->event), 15);
}
static void first(D op) {
    handle(jobs, op);
}
static void second(D op) {
    handle(jobs + 1, op);
}
static D extended(D op, D type, H data, H context) {
    CHECK(!type && !data && (context == jobs + 2 || context == jobs + 3), 16);
    handle(context, op);
    return 0;
}
static void run(D count, char **argv, D slot) {
    CHECK(count == 1 && argv && argv[0] && !argv[1], 20);
    CHECK(argv[0][0] == 'S' && argv[0][1] == (char)('0' + slot) && !argv[0][2], 21);
    Job *job = jobs + slot;
    job->id = slot;
    job->thread = GetCurrentThreadId();
    CHECK(job->thread != dispatcher, 22);
    for (D i = 0; i < 4; i++)
        CHECK(i == slot || jobs[i].thread != job->thread, 23);
    job->event = CreateEventW(0, 1, 0, 0);
    switch (slot) {
    case 0:
        job->service = RegisterServiceCtrlHandlerA(argv[0], first);
        break;
    case 1:
        job->service = RegisterServiceCtrlHandlerW(L"s1", second);
        break;
    case 2:
        job->service = RegisterServiceCtrlHandlerExA(argv[0], extended, job);
        break;
    case 3:
        job->service = RegisterServiceCtrlHandlerExW(L"S3", extended, job);
        break;
    }
    CHECK(job->service && job->event, 24);
    job->report.type = 32;
    job->report.state = 4;
    job->report.accepted = 1;
    mark('a' + slot);
    CHECK(SetServiceStatus(job->service, &job->report), 25);
    CHECK(WaitForSingleObject(job->event, 8000) == 0 && CloseHandle(job->event), 26);
    job->report.state = 1;
    job->report.checkpoint = job->report.hint = 0;
    CHECK(SetServiceStatus(job->service, &job->report), 27);
}
static void main0(D n, char **a) {
    run(n, a, 0);
}
static void main1(D n, char **a) {
    run(n, a, 1);
}
static void main2(D n, char **a) {
    run(n, a, 2);
}
static void main3(D n, char **a) {
    run(n, a, 3);
}
static DispatchA valid[] = {{"s3", main3}, {"s2", main2}, {"S0", main0}, {"S1", main1}, {0, 0}};
void start(void) {
    dispatcher = GetCurrentThreadId();
    DispatchA bad[] = {{"S0", main0}, {"s0", main1}, {0, 0}};
    CHECK(!StartServiceCtrlDispatcherA(bad) && GetLastError() == 1083, 31);
    CHECK(StartServiceCtrlDispatcherA(valid), 32);
    for (D i = 0; i < 4; ++i)
        CHECK(jobs[i].thread && jobs[i].report.state == 1, 33);
    mark('X');
    ExitProcess(0);
}
