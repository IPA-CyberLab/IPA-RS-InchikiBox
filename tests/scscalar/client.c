// Only inspect the launcher's own shared service group.
#include "../services/winsvc.h"
API int QueryServiceConfig2W(H, D, void *, D, D *);
static const W *const names[] = {L"Dnscache", L"iphlpsvc", L"netprofm", L"WinHttpAutoProxySvc"};
static const D fields[] = {3, 4, 5, 12};
void start(void) {
    H manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 10);
    for (D i = 0; i < 4; i++) {
        H status = OpenServiceW(manager, names[i], 4);
        H read = OpenServiceW(manager, names[i], 1);
        CHECK(status && read, 11);
        for (D j = 0; j < 4; j++) {
            D n = 0, buf[2] = {99, 77};
            CHECK(!QueryServiceConfig2W(status, fields[j], buf, 4, &n) &&
                  GetLastError() == 5 && buf[0] == 99, 12);
            CHECK(!QueryServiceConfig2W(read, fields[j], 0, 0, &n) &&
                  GetLastError() == 122 && n == 4, 13);
            CHECK(!QueryServiceConfig2W(read, fields[j], buf, 3, &n) &&
                  GetLastError() == 122 && n == 4 && buf[0] == 99, 14);
            CHECK(QueryServiceConfig2W(read, fields[j], buf, sizeof buf, &n) &&
                  buf[0] == 0 && buf[1] == 77, 15);
        }
        D n;
        CHECK(!QueryServiceConfig2W(read, 99, 0, 0, &n) && GetLastError() == 50, 16);
        CHECK(CloseServiceHandle(status) && CloseServiceHandle(read), 17);
        CHECK(!QueryServiceConfig2W(read, 5, 0, 0, &n) && GetLastError() == 6, 18);
    }
    CHECK(CloseServiceHandle(manager), 19);
    ExitProcess(0);
}
