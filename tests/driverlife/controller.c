// Only for the private --driver-service emulator and its bundled page.sys.
// Never send service commands to the host or a Windows reference system.
#include "../services/winsvc.h"
#include "../buffered/shared.h"
API H CreateFileW(const W *, D, D, H, D, D, H);
API int DeviceIoControl(H, D, const void *, D, H, D, D *, H);
API H GetCurrentProcess(void);
API D GetCurrentProcessId(void);
API int GetHandleInformation(H, D *);
API int DuplicateHandle(H, H, H, H *, U, int, U);
static H retired[2];
static H acquire(D rights) {
    H scm = OpenSCManagerW(0, 0, 1);
    CHECK(scm, 1);
    H h = OpenServiceW(scm, NAME, rights);
    CHECK(h && CloseServiceHandle(scm), 2);
    return h;
}
static void turn(H control, U i) {
    H query = acquire(4);
    Status status;
    CHECK(QueryServiceStatus(query, &status) && status.type == 1 && status.state == 4, 3);
    CHECK(!ControlService(query, 1, &status) && GetLastError() == 5, 4);
    CHECK(CloseServiceHandle(query), 5);
    H h = CreateFileW(L"\\\\.\\IBPage", 0xc0000000u, 0, 0, 3, 0, 0);
    CHECK(h != (H)-1, 6);
    H me = GetCurrentProcess(), alias = 0;
    CHECK(DuplicateHandle(me, h, me, &alias, 0, 0, 2) && alias && alias != h, 7);
    D n;
    // Retired references must stay dead after table reuse and driver restart.
    for (U k = 0; k < 2; k++)
        if (retired[k])
            CHECK(!GetHandleInformation(retired[k], &n) && GetLastError() == 6, 8);
    CHECK(WriteFile(h, &i, sizeof i, &n, 0) && n == sizeof i && CloseHandle(h), 9);
    CHECK(!ControlService(control, 1, &status) && GetLastError() == 170, 10);
    ReportData data;
    CHECK(DeviceIoControl(alias, Report, 0, 0, &data, sizeof data, &n, 0) && n == sizeof data, 11);
    CHECK(data.opens == i + 1 && data.cleanups == i && data.closes == i &&
              data.position == sizeof i && data.pid == GetCurrentProcessId(),
          12);
    CHECK(CloseHandle(alias), 13);
    retired[0] = h;
    retired[1] = alias;
}
void start(void) {
    H control = acquire(0x34);
    for (U pass = 0; pass < 2; pass++) {
        CHECK(StartServiceW(control, 0, 0), 14);
        mark('R');
        for (U i = 0; i < 80; i++)
            turn(control, i);
        Status status;
        CHECK(ControlService(control, 1, &status) && status.state == 1, 15);
        mark('S');
    }
    CHECK(CloseServiceHandle(control), 16);
    ExitProcess(0);
}
