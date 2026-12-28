// This owns one disposable session and only targets the four test services.
#include "../services/winsvc.h"
static H services[4];
static const W *names[] = {L"S0", L"s1", L"s2", L"S3"};
static const D order[] = {3, 0, 2, 1}, shutdown[] = {2, 0, 1, 3};
static D pid;
static void state(D slot, D wanted) {
    Process p;
    D need = 0;
    for (D i = 0; i < 250; i++) {
        CHECK(QueryServiceStatusEx(services[slot], 0, &p, 36, &need), 10);
        CHECK(p.status.type == 32, 11);
        if (p.status.state == wanted) {
            if (wanted == 4) {
                if (!pid)
                    pid = p.pid;
                CHECK(pid && pid == p.pid && p.status.accepted == 1, 12);
            } else
                CHECK(!p.pid && !p.status.accepted && !p.status.code, 13);
            return;
        }
        Sleep(2);
    }
    ExitProcess(14);
}
void start(void) {
    CHECK(!OpenSCManagerW(0, 0, 3) && GetLastError() == 5, 15);
    H m = OpenSCManagerW(0, 0, 1);
    CHECK(m, 16);
    CHECK(!OpenServiceW(m, L"S4", 4) && GetLastError() == 1060, 17);
    CHECK(!OpenServiceW(m, names[0], 0x10000) && GetLastError() == 5, 18);
    H read = OpenServiceW(m, names[1], 4);
    CHECK(read && !StartServiceW(read, 0, 0) && GetLastError() == 5, 19);
    for (D i = 0; i < 4; i++) {
        services[i] = OpenServiceW(m, names[i], 0xb4);
        CHECK(services[i], 20);
        state(i, 1);
    }
    CHECK(CloseServiceHandle(m), 21);
    for (D i = 0; i < 4; ++i) {
        D j = order[i];
        CHECK(StartServiceW(services[j], 0, 0), 22);
        state(j, 4);
        CHECK(!StartServiceW(services[j], 0, 0) && GetLastError() == 1056, 23);
    }
    Status result;
    CHECK(!ControlService(read, 1, &result) && GetLastError() == 5, 24);
    CHECK(CloseServiceHandle(read), 25);
    for (D i = 0; i < 4; i++)
        CHECK(ControlService(services[i], 4, &result) && result.state == 4, 26);
    for (D i = 0; i < 4; i++) {
        D j = shutdown[i];
        CHECK(ControlService(services[j], 1, &result) && result.state == 3, 27);
        state(j, 1);
        CHECK(!ControlService(services[j], 1, &result) && GetLastError() == 1062, 28);
        CHECK(CloseServiceHandle(services[j]), 29);
        for (D k = i + 1; k < 4; k++)
            state(shutdown[k], 4);
    }
    ExitProcess(0);
}
