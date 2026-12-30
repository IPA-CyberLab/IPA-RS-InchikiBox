// Private session fixture. The service host is selected by the launcher.
#include "../services/winsvc.h"
#include "../scpause/settings.h"
API D RegCreateKeyExW(H, const W *, D, W *, D, D, H, H *, D *);
API D RegSetValueExW(H, const W *, D, D, const void *, D);
API D RegCloseKey(H);
API D RegDeleteKeyW(H, const W *);
typedef struct {
    const W *key, *display;
    Process value;
} Row;
_Static_assert(sizeof(Row) == 56, "Win64 status row");
API W *GetCommandLineW(void);
API int EnumServicesStatusExW(H, D, D, D, void *, D, D *, D *, D *, const W *);
static H manager, target, toggle, gate, custom, settings;
static D pid, type;
static void wait_for(H h, D state) {
    Process p;
    D need;
    for (D i = 0; i < 500; i++) {
        CHECK(QueryServiceStatusEx(h, 0, &p, sizeof p, &need), 1);
        CHECK(p.status.type == type, 2);
        if (p.status.state != state) {
            Sleep(2);
            continue;
        }
        if (state == 1) {
            CHECK(!p.pid && !p.status.accepted && !p.status.code, 3);
            return;
        }
        if (!pid)
            pid = p.pid;
        CHECK(pid && pid == p.pid && !p.flags, 4);
        D pending = state == 5 || state == 6;
        CHECK(p.status.accepted == (pending || h != target ? 1u : 11u), 5);
        CHECK(p.status.checkpoint == (pending ? 7u : 0u), 6);
        CHECK(p.status.hint == (pending ? 3000u : 0u), 7);
        return;
    }
    ExitProcess(8);
}
static void listed(D state) {
    static Row rows[10];
    D need, count;
    CHECK(EnumServicesStatusExW(manager, 0, type, 1, rows, sizeof rows, &need, &count, 0, 0), 9);
    CHECK(count == (type == 32 ? 2u : 1u), 10);
    D seen = 0;
    for (D i = 0; i < count; i++) {
        const W *key = rows[i].key;
        CHECK(key[0] == 'S' && !key[2] && key[1] - '0' < (int)count, 11);
        D index = key[1] - '0';
        CHECK(index < count && rows[i].value.pid == pid, 12);
        CHECK(rows[i].value.status.state == (index ? 4 : state), 13);
        seen |= 1u << index;
    }
    CHECK(seen == (1u << count) - 1, 14);
}
static void transition(D code) {
    D pending = code == 2 ? 6 : 5, final = code == 2 ? 7 : 4;
    Status s;
    CHECK(ControlService(toggle, code, &s) && s.state == pending && s.accepted == 1, 15);
    wait_for(target, pending);
    listed(pending);
    CHECK(!ControlService(toggle, code, &s) && GetLastError() == 1052 && s.state == pending, 16);
    CHECK(ControlService(target, 4, &s) && s.state == pending && s.checkpoint == 7, 17);
    CHECK(SetEvent(gate), 18);
    wait_for(target, final);
    listed(final);
    CHECK(ControlService(target, 4, &s) && s.state == final && s.accepted == 11, 19);
    // The handler explicitly rejects a repeated control.
    s.state = 0;
    CHECK(!ControlService(toggle, code, &s) && GetLastError() == 1052 && s.state == final, 20);
}
// Read the old value through a private command, notify the service
// of a settings change, then read back the new value. Only the fixture
// worker reads user settings. No host registry is involved.
static void reload(D state, const W *text) {
    Status s = {.state = 1234};
    CHECK(!RegSetValueExW(settings, L"都市", 0, 1, text, 6), 35);
    CHECK(!ControlService(toggle, 128, &s) && GetLastError() == 5 && s.state == 1234, 36);
    CHECK(!ControlService(custom, 6, &s) && GetLastError() == 5 && s.state == 1234, 37);
    CHECK(ControlService(custom, 128, &s) && s.state == state, 38);
    CHECK(ControlService(toggle, 6, &s) && s.state == state, 39);
    CHECK(ControlService(custom, 128, &s) && s.state == state, 40);
    CHECK(ControlService(custom, 255, &s) && s.state == state, 41);
    s.state = 1234;
    CHECK(!ControlService(custom, 129, &s) && GetLastError() == 120 && s.state == 1234, 42);
    const D invalid[] = {0, 0x10, 127, 256, 0x180, 0xffffffff};
    for (D i = 0; i < sizeof invalid / sizeof *invalid; i++)
        CHECK(!ControlService(custom, invalid[i], &s) && GetLastError() == 1052 && s.state == 1234,
              43);
    wait_for(target, state);
}
static void stop(H h) {
    Status s;
    CHECK(ControlService(h, 1, &s) && s.state == 3 && s.checkpoint == 7, 21);
    wait_for(h, 1);
    CHECK(!ControlService(h, 1, &s) && GetLastError() == 1062 && s.state == 1, 22);
    CHECK(CloseServiceHandle(h), 23);
}
void start(void) {
    const W *p = GetCommandLineW();
    while (*p && *p != ' ')
        p++;
    CHECK(*p && (p[1] == 'G' || p[1] == 'S') && !p[2], 24);
    int group = p[1] == 'G';
    type = group ? 32 : 16;
    manager = OpenSCManagerW(0, 0, 5);
    target = OpenServiceW(manager, L"S0", 0xb4);
    toggle = OpenServiceW(manager, L"S0", 0x40);
    gate = CreateEventW(0, 0, 0, L"InchikiPauseGate");
    CHECK(manager && target && toggle && gate, 25);
    Status s = {.state = 1234};
    CHECK(!ControlService(target, 2, &s) && GetLastError() == 5 && s.state == 1234, 26);
    CHECK(!ControlService(toggle, 2, &s) && GetLastError() == 1062 && s.state == 1, 27);
    CHECK(!QueryServiceStatus(toggle, &s) && GetLastError() == 5, 28);
    custom = OpenServiceW(manager, L"S0", 0x100);
    CHECK(custom, 44);
    D created;
    CHECK(!RegCreateKeyExW(UserRoot, Settings, 0, 0, 0, 0x20006, 0, &settings, &created) &&
              created == 1,
          45);
    mark('T');
    CHECK(StartServiceW(target, 0, 0), 29);
    wait_for(target, 4);
    H peer = 0;
    if (group) {
        peer = OpenServiceW(manager, L"S1", 0xf4);
        CHECK(peer && StartServiceW(peer, 0, 0), 30);
        wait_for(peer, 4);
        CHECK(!ControlService(peer, 2, &s) && GetLastError() == 1052 && s.state == 4, 31);
        CHECK(!ControlService(peer, 6, &s) && GetLastError() == 1052 && s.state == 4, 46);
    }
    reload(4, L"東京");
    transition(2);
    reload(7, L"大阪");
    CHECK(!StartServiceW(target, 0, 0) && GetLastError() == 1056, 32);
    if (peer)
        CHECK(ControlService(peer, 4, &s) && s.state == 4, 33);
    transition(3);
    transition(2);
    if (peer)
        stop(peer);
    stop(target);
    CHECK(!RegCloseKey(settings) && !RegDeleteKeyW(UserRoot, Settings), 47);
    CHECK(CloseServiceHandle(custom), 48);
    CHECK(CloseServiceHandle(toggle) && CloseServiceHandle(manager) && CloseHandle(gate), 34);
    ExitProcess(0);
}
