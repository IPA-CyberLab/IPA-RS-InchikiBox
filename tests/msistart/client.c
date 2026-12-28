// Session-only integration test. Keep the client alive until both the new
// service and the system service are independently visible through SCM.
#include "../services/winsvc.h"
API D MsiInstallProductW(const W *, const W *);
static D query(H manager, const W *name, D type) {
    H h = OpenServiceW(manager, name, 4);
    CHECK(h, 31);
    Process info;
    D need;
    CHECK(QueryServiceStatusEx(h, 0, &info, sizeof info, &need), 32);
    CHECK(info.pid && info.status.type == type && info.status.state == 4 &&
              (info.status.accepted & 1) && !info.status.code && !info.status.specific,
          33);
    CHECK(CloseServiceHandle(h), 34);
    return info.pid;
}
void start(void) {
    H manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager && !OpenServiceW(manager, NAME, 4) && GetLastError() == 1060, 11);
    D host = query(manager, L"msiserver", 32);
    CHECK(!MsiInstallProductW(L"D:\\Package.msi", L"TARGETDIR=\"C:\\Inchiki\""), 12);
    D job = query(manager, NAME, 16);
    CHECK(job != host && host == query(manager, L"msiserver", 32), 13);
    CHECK(!OpenServiceW(manager, NAME, 0x20) && GetLastError() == 5, 14);
    CHECK(CloseServiceHandle(manager), 15);
    mark('L');
    ExitProcess(0);
}
