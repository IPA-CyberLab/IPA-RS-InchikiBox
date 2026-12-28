// Service controls are serialized by the broker. Repeat a permission
// check before the running state and after the stop request.
static Status status = {16, 2, 0, 0, 0, 1, 1500};
static H control, stop;
static D phase;
static D handler(D command, D type, H data, H context) {
    CHECK(!type && !data && context == &status, 60);
    if (command == 4) {
        CHECK(phase < Phases, 61);
        change(phase++);
        CHECK(SetServiceStatus(control, &status), 62);
        return 0;
    }
    if (command != 1)
        return 120;
    CHECK(phase == Phases, 63);
    status.state = 3;
    status.accepted = 0;
    status.checkpoint = 1;
    status.hint = 1000;
    CHECK(SetServiceStatus(control, &status) && SetEvent(stop), 64);
    return 0;
}
static void serve(D argc, W **argv) {
    CHECK(argc == 1 && argv && argv[0], 65);
    control = RegisterServiceCtrlHandlerExW(NAME, handler, &status);
    CHECK(control && SetServiceStatus(control, &status), 66);
    denied();
    stop = CreateEventW(0, 1, 0, 0);
    CHECK(stop, 67);
    status.state = 4;
    status.accepted = 1;
    status.checkpoint = status.hint = 0;
    CHECK(SetServiceStatus(control, &status), 68);
    CHECK(!WaitForSingleObject(stop, 5000) && CloseHandle(stop), 69);
    denied();
    status.state = 1;
    status.checkpoint = status.hint = 0;
    CHECK(SetServiceStatus(control, &status), 70);
}
static Dispatch table[] = {{NAME, serve}, {0, 0}};
void start(void) {
    CHECK(StartServiceCtrlDispatcherW(table) && phase == Phases, 71);
    ExitProcess(0);
}
