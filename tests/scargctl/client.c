// Controller for our own dispatcher argument fixtures.
#include "../services/winsvc.h"
API W *GetCommandLineW(void);
API int StartServiceA(H, D, const char **);
static void wait_for(H f, D target) {
    Status s;
    for (D i = 0; i < 250; i++) {
        CHECK(QueryServiceStatus(f, &s), 1);
        if (s.state == target)
            return;
        Sleep(2);
    }
    ExitProcess(2);
}
static void boundaries(H f) {
    const char *missing[] = {"one", 0};
    CHECK(!StartServiceW(f, 17, 0) && GetLastError() == 87, 3);
    CHECK(!StartServiceA(f, 1, 0) && GetLastError() == 87, 4);
    CHECK(!StartServiceA(f, 2, missing) && GetLastError() == 87, 5);
    const W *args[16];
    static W field[997];
    for (D i = 0; i < 996; i++)
        field[i] = 'X';
    args[0] = L"東京";
    args[1] = L"";
    args[2] = L"two words";
    args[3] = L"\xd83d\xde80";
    args[4] = field;
    for (D i = 5; i < 16; ++i)
        args[i] = L"";
    CHECK(!StartServiceW(f, 16, args) && GetLastError() == 206, 6);
    wait_for(f, 1);
    field[995] = 0;
    CHECK(StartServiceW(f, 16, args), 7);
    field[0] = 'Y';
}
static void stop(H f) {
    Status s;
    CHECK(ControlService(f, 1, &s) && s.state == 3, 8);
    wait_for(f, 1);
    CHECK(CloseServiceHandle(f), 9);
}
void start(void) {
    const W *p = GetCommandLineW();
    while (*p && *p != ' ')
        ++p;
    CHECK(*p && p[1] && !p[2], 10);
    int group = p[1] == 'G';
    H manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 11);
    H f = OpenServiceW(manager, group ? L"S0" : L"Wide", 0x34);
    CHECK(f, 12);
    mark('C');
    const char *ansi[] = {"A", "\x93\x8c\x8b\x9e", ""};
    if (group) {
        H next = OpenServiceW(manager, L"S1", 0x34);
        const W *args[] = {L"先", L"", L"two words"};
        CHECK(next && StartServiceW(f, 3, args), 13);
        wait_for(f, 4);
        CHECK(StartServiceA(next, 3, ansi), 14);
        wait_for(next, 4);
        stop(next);
    } else if (p[1] == 'W')
        boundaries(f);
    else
        CHECK(p[1] == 'A' && StartServiceA(f, 3, ansi), 15);
    wait_for(f, 4);
    stop(f);
    CHECK(CloseServiceHandle(manager), 16);
    ExitProcess(0);
}
