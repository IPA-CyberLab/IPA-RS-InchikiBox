// Isolated controller for --driver-service. No service installation, no
// remote SCM, and no arbitrary path. Do not run against a Windows host.
#include "../services/winsvc.h"
#include "../buffered/shared.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int DeviceIoControl(H, D, const void *, D, H, D, D *, H);
API int GetHandleInformation(H, D *);
API D GetCurrentProcessId(void);
static Status s;
static H open_page(void) {
    return CreateFileW(L"\\\\.\\IBPage", 0xc0000000, 0, 0, 3, 0, 0);
}
static void absent(void) {
    CHECK(open_page() == (H)-1 && GetLastError() == 2, 31);
}
static void state(H h, D wanted, D code) {
    Process p;
    D size = 0;
    CHECK(QueryServiceStatusEx(h, 0, &p, sizeof p, &size), 32);
    CHECK(p.status.type == 1 && p.status.state == wanted, 33);
    CHECK(p.status.accepted == (wanted == 4) && p.status.code == code, 34);
    CHECK(!p.status.hint && !p.status.checkpoint && !p.pid && !p.flags, 35);
}
void start(void) {
    H manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 1);
    H deny = OpenServiceW(manager, L"Denied", 20);
    if (deny) {
        for (D i = 0; i < 2; i++) {
            CHECK(!StartServiceW(deny, 0, 0) && GetLastError() == 5, 41);
            state(deny, 1, 5);
            absent();
        }
        CHECK(CloseServiceHandle(deny) && CloseServiceHandle(manager), 42);
        mark('F');
        ExitProcess(0);
    }
    CHECK(GetLastError() == 1060, 2);
    H read = OpenServiceW(manager, NAME, 4);
    CHECK(read && !StartServiceW(read, 0, 0) && GetLastError() == 5, 3);
    H h = OpenServiceW(manager, L"iboxtest-f64a19d5", 0xb4);
    CHECK(h && CloseServiceHandle(manager), 4);
    state(read, 1, 0);
    absent();
    CHECK(!ControlService(h, 1, &s) && GetLastError() == 1062, 5);
    mark('C');
    H prior = 0;
    for (D i = 0; i < 2; i++) {
        CHECK(StartServiceW(h, 0, 0), 6);
        state(read, 4, 0);
        CHECK(!StartServiceW(h, 0, 0) && GetLastError() == 1056, 7);
        CHECK(ControlService(h, 4, &s) && s.type == 1 && s.state == 4, 8);
        mark('R');
        H file = open_page();
        CHECK(file != (H)-1 && file != prior, 9);
        D n;
        if (prior)
            CHECK(!GetHandleInformation(prior, &n) && GetLastError() == 6, 10);
        ReportData data;
        CHECK(DeviceIoControl(file, Report, 0, 0, &data, sizeof data, &n, 0) && n == sizeof data,
              11);
        CHECK(data.opens == 1 && !data.closes && !data.position &&
                  data.pid == GetCurrentProcessId(),
              12);
        CHECK(!ControlService(read, 1, &s) && GetLastError() == 5, 13);
        CHECK(!ControlService(h, 1, &s) && GetLastError() == 170, 14);
        state(read, 4, 0);
        CHECK(WriteFile(file, "XYZ", 3, &n, 0) && n == 3, 15);
        mark('I');
        CHECK(CloseHandle(file), 16);
        prior = file;
        CHECK(ControlService(h, 1, &s) && s.state == 1 && !s.accepted, 17);
        state(read, 1, 0);
        absent();
        mark('S');
    }
    CHECK(CloseServiceHandle(read) && CloseServiceHandle(h), 18);
    ExitProcess(0);
}
