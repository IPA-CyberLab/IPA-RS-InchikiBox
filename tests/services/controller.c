// This client only controls the pre-provisioned, disposable test service.
// Run it in the isolated --service session, never against a host SCM.
#include "winsvc.h"
static Status s;
static void await_state(H service, D target) {
    for (D i = 0; i < 200; i++) {
        CHECK(QueryServiceStatus(service, &s), 14);
        if (s.state == target)
            return;
        Sleep(2);
    }
    ExitProcess(15);
}
void start(void) {
    H manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 1);
    H read = OpenServiceW(manager, NAME, 4);
    CHECK(read && !StartServiceW(read, 0, 0) && GetLastError() == 5, 2);
    CHECK(QueryServiceStatus(read, &s) && s.type == 16 && s.state == 1, 3);
    H job = OpenServiceW(manager, L"iboxtest-f64a19d5", 0xb4);
    CHECK(job && CloseServiceHandle(manager), 4);
    CHECK(!ControlService(job, 1, &s) && GetLastError() == 1062, 5);
    mark('C');
    CHECK(StartServiceW(job, 0, 0), 6);
    CHECK(!StartServiceW(job, 0, 0) && GetLastError() == 1056, 7);
    await_state(read, 4);
    Process p;
    D need = 0;
    CHECK(!QueryServiceStatusEx(job, 0, &p, 35, &need) && GetLastError() == 122 && need == 36, 8);
    CHECK(QueryServiceStatusEx(job, 0, &p, 36, &need) && p.status.state == 4 && p.pid, 9);
    CHECK(ControlService(job, 4, &s) && s.state == 4, 10);
    CHECK(ControlService(job, 1, &s) && s.state == 3, 11);
    await_state(read, 1);
    CHECK(!s.code && !s.specific && !s.accepted, 12);
    CHECK(CloseServiceHandle(read) && CloseServiceHandle(job), 13);
    ExitProcess(0);
}
