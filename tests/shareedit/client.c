#include "../shareview/api.h"
static Status status = {16, 2, 0, 0, 0, 1, 1500};
static H control, stop;
static D phases;
static void publish(void) {
    static Share bad = {SHARE, 0, L"仕事用", 0, 0xffffffff, 0, PATH, 0, 0, 0};
    bad.path = L"C:\\Inchiki\\nothing";
    CHECK(NetShareAdd(0, 2, &bad, 0) == 2116, 61);
    bad.path = L"\\\\elsewhere\\folder";
    CHECK(NetShareAdd(0, 2, &bad, 0) == 2117, 62);
    bad.path = PATH;
    bad.security = &bad;
    CHECK(NetShareAdd(0, 502, &bad, 0) == 50, 63);
    CHECK(!NetShareAdd(0, 502, &disk, 0) && NetShareAdd(0, 2, &disk, 0) == 2118, 64);
    Share *view = 0;
    CHECK(!NetShareGetInfo(0, SHARE, 502, &view), 65);
    CHECK(view && equal(view->name, SHARE) && equal(view->path, PATH) &&
              view->limit == 0xffffffff && !view->kind && !view->security,
          66);
    CHECK(!NetApiBufferFree(view), 67);
}
static D handler(D command, D type, H data, H context) {
    CHECK(!type && !data && context == &status, 60);
    if (command == 4) {
        if (!phases)
            publish();
        else if (phases == 1) {
            const W *next = L"変更済";
            CHECK(!NetShareSetInfo(0, SHARE, 1004, &next, 0), 68);
        } else {
            CHECK(phases == 2 && NetShareDel(0, SHARE, 1) == 87, 69);
            CHECK(!NetShareDel(0, SHARE, 0) && NetShareDel(0, SHARE, 0) == 2310, 70);
        }
        phases++;
        CHECK(SetServiceStatus(control, &status), 71);
        return 0;
    }
    if (command != 1)
        return 120;
    CHECK(phases == 3, 72);
    status.state = 3;
    status.accepted = 0;
    status.checkpoint = 1;
    status.hint = 1000;
    CHECK(SetServiceStatus(control, &status) && SetEvent(stop), 73);
    return 0;
}
static void serve(D argc, W **argv) {
    CHECK(argc == 1 && argv && argv[0], 74);
    control = RegisterServiceCtrlHandlerExW(NAME, handler, &status);
    CHECK(control && SetServiceStatus(control, &status), 75);
    CHECK(NetShareAdd(0, 2, &disk, 0) == 5, 76);
    stop = CreateEventW(0, 1, 0, 0);
    CHECK(stop, 77);
    status.state = 4;
    status.accepted = 1;
    status.checkpoint = status.hint = 0;
    CHECK(SetServiceStatus(control, &status), 78);
    CHECK(!WaitForSingleObject(stop, 5000) && CloseHandle(stop), 79);
    CHECK(NetShareAdd(0, 2, &disk, 0) == 5, 80);
    status.state = 1;
    status.checkpoint = status.hint = 0;
    CHECK(SetServiceStatus(control, &status), 81);
}
static Dispatch table[] = {{NAME, serve}, {0, 0}};
void start(void) {
    CHECK(StartServiceCtrlDispatcherW(table) && phases == 3, 82);
    ExitProcess(0);
}
