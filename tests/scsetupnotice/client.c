// Run only in the private service fixture. No host path or account is used.
#include "../services/winsvc.h"
#include "../services/notice.h"
API D MsiInstallProductW(const W *, const W *);
API D NotifyServiceStatusChangeW(H, D, Request *);
API H LocalFree(H);
API D SleepEx(D, int);
static Request notice;
static D issuer;
static volatile D calls;
static void created(void *p) {
    CHECK(p == &notice && GetCurrentThreadId() == issuer && !calls, 21);
    CHECK(!notice.result && notice.change == 128 && notice.cookie == &issuer && notice.list, 22);
    const W *names = notice.list;
    static const W expected[] = L"/" NAME L"\0";
    for (D i = 0; i < sizeof(expected) / sizeof(W); i++)
        CHECK(names[i] == expected[i], 23);
    CHECK(!LocalFree(notice.list), 24);
    calls++;
}
void start(void) {
    H manager = OpenSCManagerW(0, 0, 5);
    CHECK(manager && !OpenServiceW(manager, NAME, 4) && GetLastError() == 1060, 11);
    issuer = GetCurrentThreadId();
    notice.version = 2;
    notice.fn = created;
    notice.cookie = &issuer;
    CHECK(!NotifyServiceStatusChangeW(manager, 128 | 256, &notice), 12);
    D error = MsiInstallProductW(L"D:\\Package.msi", L"TARGETDIR=\"C:\\Inchiki\"");
    if (error) {
        CHECK(error == 1603 || error == 50 || error == 1633, 13);
        CHECK(!SleepEx(0, 1) && !calls && !notice.list && !notice.change, 14);
        CHECK(!OpenServiceW(manager, NAME, 4) && GetLastError() == 1060, 15);
    } else {
        if (!calls)
            CHECK(SleepEx(2000, 1) == 192, 16);
        CHECK(calls == 1 && !SleepEx(0, 1), 17);
        H job = OpenServiceW(manager, NAME, 4);
        Process info;
        D need;
        CHECK(job && QueryServiceStatusEx(job, 0, &info, sizeof info, &need), 18);
        CHECK(info.status.state == 4 && info.pid && CloseServiceHandle(job), 19);
    }
    CHECK(CloseServiceHandle(manager) && !SleepEx(0, 1), 20);
    mark(error == 1633 ? 'M' : error ? 'F' : 'C');
    ExitProcess(error ? 1 : 0);
}
