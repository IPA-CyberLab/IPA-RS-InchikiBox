// Only query this image. No host process discovery is needed.
#include "../msipkg/output.h"
API Q OpenProcess(D, int, D);
API D GetCurrentProcessId(void);
API Q GetCurrentProcess(void);
API D GetPriorityClass(Q);
API D GetProcessId(Q);
API int GetExitCodeProcess(Q, D *);
API int GetProcessTimes(Q, Q *, Q *, Q *, Q *);
API int GetProcessHandleCount(Q, D *);
API int QueryFullProcessImageNameW(Q, D, W *, D *);
API D WaitForSingleObject(Q, D);
API D GetLastError(void);
API int TerminateProcess(Q, D);
static W mine[512], other[512];
static volatile D work;
void start(void) {
    Q me = GetCurrentProcess(), created = 0, ended = 0, kernel = 0, user = 0;
    D pid = GetCurrentProcessId(), status = 0;
    CHECK(me == ~(Q)0 && pid, 11);
    Q h = OpenProcess(0x101000, 0, pid);
    CHECK(h && GetProcessId(h) == pid && GetPriorityClass(h) == GetPriorityClass(me), 12);
    CHECK(GetExitCodeProcess(h, &status) && status == 259, 13);
    CHECK(WaitForSingleObject(h, 0) == 258, 14);
    CHECK(GetProcessTimes(h, &created, &ended, &kernel, &user) && created, 15);
    Q born = 0, stop = 0, k = 0, u = 0;
    for (D i = 0; i < 1000; i++)
        work += i;
    CHECK(GetProcessTimes(me, &born, &stop, &k, &u) && created == born && k + u >= kernel + user,
          16);
    D a = 512, b = 512;
    CHECK(QueryFullProcessImageNameW(me, 0, mine, &a) &&
              QueryFullProcessImageNameW(h, 0, other, &b) && same(mine, other) && a == b && a,
          17);
    Q q = OpenProcess(0x400, 0, pid);
    CHECK(q && GetProcessId(q) == pid && GetProcessHandleCount(q, &status) && status >= 2, 18);
    CHECK(CloseHandle(q), 19);
    CHECK(!GetProcessTimes(q, &born, &stop, &k, &u), 20);
    D stale = GetLastError();
    append("priority=");
    number(GetPriorityClass(h) == 32);
    append(" current=");
    number(work);
    append(" stale=");
    number(stale);
    CHECK(CloseHandle(h), 21);
    if (private_profile()) {
        CHECK(!OpenProcess(0x1000, 0, 0) && GetLastError() == 87, 22);
        CHECK(!OpenProcess(0x20, 0, pid) && GetLastError() == 5, 23);
        Q opaque = OpenProcess(0x100000, 0, pid);
        CHECK(opaque && !GetProcessId(opaque) && GetLastError() == 5, 24);
        CHECK(!TerminateProcess(opaque, 93) && GetLastError() == 5 && CloseHandle(opaque), 25);
        Q end = OpenProcess(1, 0, pid);
        CHECK(end && !GetPriorityClass(end) && GetLastError() == 5, 26);
        TerminateProcess(end, 79);
        ExitProcess(27);
    }
    finish(0);
}
