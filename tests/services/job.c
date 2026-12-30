#include "winsvc.h"
#ifdef CONTROL_ARGUMENTS
#include "../msiargs/arguments.h"
#endif
#ifdef SERVICE_COMMAND
#include "../msicommand/verify.h"
#endif
#ifdef LOCAL_JOB
#include "../svclocal/pipe.h"
#endif
#ifdef ROUTE_JOB
#include "../svcroute/check.h"
#endif
static H status, stop;
static D dispatcher, main_thread;
static Status report = {16, 2, 0, 0, 0, 1, 2000};
static D handler(D control, D kind, H data, H context) {
    CHECK(dispatcher == GetCurrentThreadId() && !kind && !data && context == &report, 31);
    if (control == 4) {
        mark('I');
        CHECK(SetServiceStatus(status, &report), 32);
        return 0;
    }
    if (control != 1)
        return 120;
    report.state = 3;
    report.accepted = 0;
    report.hint = 1000;
    report.checkpoint = 1;
    CHECK(SetServiceStatus(status, &report), 33);
    mark('P');
    CHECK(SetEvent(stop), 34);
    return 0;
}
static void service_main(D argc, W **argv) {
    main_thread = GetCurrentThreadId();
#ifdef CONTROL_ARGUMENTS
    CHECK(dispatcher != main_thread && argv && argv[0], 21);
    control_arguments(argc, argv);
#else
    CHECK(dispatcher != main_thread && argc == 1 && argv && argv[0], 21);
#endif
    for (D i = 0; i < sizeof NAME / 2; i++)
        CHECK(argv[0][i] == NAME[i], 22);
    status = RegisterServiceCtrlHandlerExW(NAME, handler, &report);
    CHECK(status && SetServiceStatus(status, &report), 23);
    stop = CreateEventW(0, 1, 0, 0);
    CHECK(stop, 24);
#ifdef LOCAL_JOB
    listen_local();
#endif
#ifdef ROUTE_JOB
    query_network();
    mark('N');
#endif
    mark('R');
    report.state = 4;
    report.accepted = 1;
    report.checkpoint = report.hint = 0;
    CHECK(SetServiceStatus(status, &report), 25);
#ifdef LOCAL_JOB
    handle_local();
#endif
#ifdef ROUTE_JOB
    // Run while the client is issuing its own queries or disconnecting.
    for (unsigned i = 0; i < 3; ++i)
        query_network();
#endif
    CHECK(WaitForSingleObject(stop, 4000) == 0 && CloseHandle(stop), 26);
    CHECK(GetCurrentThreadId() == main_thread, 27);
#ifdef ROUTE_JOB
    // The group must outlive us, even after the stop event.
    query_network();
    mark('Q');
#endif
    report.state = 1;
    report.checkpoint = report.hint = 0;
    mark('S');
    CHECK(SetServiceStatus(status, &report), 28);
}
static Dispatch table[] = {{NAME, service_main}, {0, 0}};
void start(void) {
    dispatcher = GetCurrentThreadId();
    mark('D');
#ifdef SERVICE_COMMAND
    verify_line();
#endif
    CHECK(StartServiceCtrlDispatcherW(table), 29);
    CHECK(report.state == 1 && dispatcher == GetCurrentThreadId(), 30);
    mark('X');
    ExitProcess(0);
}
