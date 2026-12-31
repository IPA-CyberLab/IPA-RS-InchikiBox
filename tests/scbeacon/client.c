// A noninteractive service with an explicit stop path and one session-local
// request/response pair. The busy path never accesses the operator desktop.
#define SILENT_SERVICE
#include "../services/winsvc.h"
#include "events.h"
API D WaitForMultipleObjects(D, const H *, int, D);
static H registered, stopped;
static Status state = {16, 2, 0, 0, 0, 1, 3000};
static D control(D code, D type, H data, H context) {
    CHECK(!type && !data && context == &state, 2);
    if (code == 4)
        return SetServiceStatus(registered, &state) ? 0 : GetLastError();
    if (code != 1)
        return 120;
    state.state = 3;
    state.accepted = 0;
    state.checkpoint = 1;
    state.hint = 2000;
    CHECK(SetServiceStatus(registered, &state) && SetEvent(stopped), 3);
    return 0;
}
static void serve(D argc, W **argv) {
    CHECK(argc == 1 && argv && *argv, 4);
    for (unsigned i = 0; i < sizeof NAME / sizeof(W); ++i)
        CHECK(argv[0][i] == NAME[i], 5);
    registered = RegisterServiceCtrlHandlerExW(NAME, control, &state);
    CHECK(registered && SetServiceStatus(registered, &state), 6);
    stopped = CreateEventW(0, 1, 0, 0);
    H request = CreateEventW(0, 0, 0, REQUEST);
    CHECK(stopped && request && GetLastError() != 183, 7);
    H answer = CreateEventW(0, 0, 0, RESPONSE);
    CHECK(answer && GetLastError() != 183, 8);
    H handles[] = {stopped, request};
    state.state = 4;
    state.accepted = 1;
    state.checkpoint = state.hint = 0;
    CHECK(SetServiceStatus(registered, &state), 9);
    for (;;) {
        D wake = WaitForMultipleObjects(2, handles, 0, ~0u);
        if (wake == 0)
            break;
        CHECK(wake == 1 && SetEvent(answer), 10);
    }
    CHECK(CloseHandle(answer) && CloseHandle(request) && CloseHandle(stopped), 11);
    state.state = 1;
    state.hint = state.checkpoint = 0;
    CHECK(SetServiceStatus(registered, &state), 12);
}
void start(void) {
    static Dispatch table[] = {{NAME, serve}, {0, 0}};
    CHECK(StartServiceCtrlDispatcherW(table) && state.state == 1, 13);
    ExitProcess(0);
}
