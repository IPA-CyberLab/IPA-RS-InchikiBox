// A service installed by the private test MSI. A probe can be answered
// only after the next ordered disconnect/connect pair has run on HandlerEx.
#define SILENT_SERVICE
#include "../services/winsvc.h"
#include "../scbeacon/events.h"
API D WaitForMultipleObjects(D, const H *, int, D);
API D GetCurrentProcessId(void);
API int ProcessIdToSessionId(D, D *);
static H registered, stopped, attached;
static D dispatch_thread, steps, replies;
static Status state = {16, 2, 0, 0, 0, 1, 3000};
static D control(D code, D reason, H data, H context) {
    CHECK(context == &state && GetCurrentThreadId() == dispatch_thread, 2);
    if (code == 14) {
        const D *event = data;
        CHECK(event && event[0] == 8 && event[1] == 1, 3);
        CHECK(steps < 5 && reason == ((steps & 1) ? 4u : 3u), 4);
        ++steps;
        if (reason == 3)
            CHECK(SetEvent(attached), 5);
        return 0;
    }
    CHECK(code == 1 && !reason && !data && steps == 5 && replies == 3, 6);
    state.state = 3;
    state.accepted = 0;
    state.checkpoint = 1;
    state.hint = 2000;
    CHECK(SetServiceStatus(registered, &state) && SetEvent(stopped), 7);
    return 0;
}
static void serve(D argc, W **argv) {
    CHECK(argc == 1 && argv && *argv && GetCurrentThreadId() != dispatch_thread, 8);
    D id = 99;
    CHECK(ProcessIdToSessionId(GetCurrentProcessId(), &id) && !id, 9);
    registered = RegisterServiceCtrlHandlerExW(NAME, control, &state);
    CHECK(registered && SetServiceStatus(registered, &state), 10);
    stopped = CreateEventW(0, 1, 0, 0);
    attached = CreateEventW(0, 0, 0, 0);
    H request = CreateEventW(0, 0, 0, REQUEST);
    CHECK(stopped && attached && request && GetLastError() != 183, 11);
    H response = CreateEventW(0, 0, 0, RESPONSE);
    CHECK(response && GetLastError() != 183, 12);
    H handles[] = {stopped, request};
    state.state = 4;
    state.accepted = 0x81;
    state.checkpoint = state.hint = 0;
    CHECK(SetServiceStatus(registered, &state), 13);
    for (;;) {
        D wake = WaitForMultipleObjects(2, handles, 0, ~0u);
        if (wake == 0)
            break;
        CHECK(wake == 1 && !WaitForSingleObject(attached, 1500), 14);
        CHECK(steps == 2 * replies + 1, 15);
        ++replies;
        CHECK(SetEvent(response), 16);
    }
    CHECK(CloseHandle(stopped) && CloseHandle(request) && CloseHandle(response) &&
              CloseHandle(attached),
          17);
    state.state = 1;
    state.hint = state.checkpoint = 0;
    CHECK(SetServiceStatus(registered, &state), 18);
}
void start(void) {
    static Dispatch table[] = {{NAME, serve}, {0, 0}};
    dispatch_thread = GetCurrentThreadId();
    CHECK(StartServiceCtrlDispatcherW(table) && state.state == 1, 19);
    ExitProcess(0);
}
