#include "dispatch.h"
static H handle, done;
static D thread;
static Status report = {16, 2, 0, 0, 0, 1, 2000};
static void control(D op) {
    CHECK(GetCurrentThreadId() == thread && report.state == 4, 31);
    if (op == 4) {
        mark('I');
        CHECK(SetServiceStatus(handle, &report), 32);
        return;
    }
    CHECK(op == 1, 33);
    report.state = 3;
    report.accepted = 0;
    report.hint = 1000;
    report.checkpoint = 1;
    CHECK(SetServiceStatus(handle, &report), 34);
    mark('P');
    CHECK(SetEvent(done), 35);
}
static D extended(D op, D type, H data, H context) {
    CHECK(!type && !data && context == &report, 36);
    control(op);
    return 0;
}
static int same(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static void run(D argc, char **argv) {
    CHECK(argc == 1 && argv && argv[0] && !argv[1] && GetCurrentThreadId() != thread, 21);
    int jp = same(argv[0], "\x93\xfa\x96\x7b\x8c\xea");
    CHECK(jp || same(argv[0], "IBoxTest-F64A19D5"), 22);
    CHECK(!RegisterServiceCtrlHandlerA("Missing", control) && GetLastError() == 1083, 23);
    handle = jp ? RegisterServiceCtrlHandlerExA(argv[0], extended, &report)
                : RegisterServiceCtrlHandlerA(argv[0], control);
    CHECK(handle && SetServiceStatus(handle, &report), 24);
    CHECK(!RegisterServiceCtrlHandlerA(argv[0], control) && GetLastError() == 1056, 25);
    done = CreateEventW(0, 1, 0, 0);
    CHECK(done, 26);
    mark(jp ? 'J' : 'R');
    report.state = 4;
    report.accepted = 1;
    report.checkpoint = report.hint = 0;
    CHECK(SetServiceStatus(handle, &report), 27);
    CHECK(WaitForSingleObject(done, 4000) == 0 && CloseHandle(done), 28);
    report.state = 1;
    report.checkpoint = report.hint = 0;
    mark('S');
    CHECK(SetServiceStatus(handle, &report), 29);
}
void start(void) {
    DispatchA table[] = {{"", run}, {0, 0}};
    thread = GetCurrentThreadId();
    CHECK(!RegisterServiceCtrlHandlerA("Early", control) && GetLastError() == 1063, 40);
    mark('D');
    CHECK(StartServiceCtrlDispatcherA(table), 41);
    CHECK(thread == GetCurrentThreadId() && report.state == 1, 42);
    mark('X');
    ExitProcess(0);
}
