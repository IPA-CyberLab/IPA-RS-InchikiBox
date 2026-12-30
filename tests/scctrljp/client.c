// Create one demand-start service on our virtual SCM only.
#include "../services/winsvc.h"
API H CreateServiceW(H, const W *, const W *, D, D, D, D, const W *, const W *, D *, const W *,
                     const W *, const W *);
API int DeleteService(H);
static void wait_state(H f, D wanted) {
    for (D i = 0; i < 200; ++i) {
        Status status;
        CHECK(QueryServiceStatus(f, &status), 10);
        if (status.state == wanted)
            return;
        Sleep(2);
    }
    ExitProcess(11);
}
void start(void) {
    H m = OpenSCManagerW(0, 0, 3);
    CHECK(m, 1);
    H f = CreateServiceW(m, L"日本語", L"日本語テスト", 0x100b4, 16, 3, 1, L"C:\\Inchiki\\job.exe",
                         0, 0, 0, 0, 0);
    CHECK(f, 2);
    mark('C');
    CHECK(StartServiceW(f, 0, 0), 3);
    wait_state(f, 4);
    Status status;
    CHECK(ControlService(f, 4, &status) && status.state == 4, 4);
    CHECK(ControlService(f, 1, &status) && status.state == 3, 5);
    wait_state(f, 1);
    CHECK(DeleteService(f) && CloseServiceHandle(f), 6);
    CHECK(!OpenServiceW(m, L"日本語", 4) && GetLastError() == 1060, 7);
    CHECK(CloseServiceHandle(m), 8);
    ExitProcess(0);
}
