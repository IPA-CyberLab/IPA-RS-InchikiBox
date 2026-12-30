// Only the virtual service manager with the explicitly supplied job.exe.
#include "../services/winsvc.h"
typedef struct {
    D type, start, error;
    W *path, *group;
    D tag;
    W *dependencies, *user, *label;
} Config;
_Static_assert(sizeof(Config) == 64 && __builtin_offsetof(Config, label) == 56, "Win64 config");
API W *GetCommandLineW(void);
API H CreateServiceW(H, const W *, const W *, D, D, D, D, const W *, const W *, D *, const W *,
                     const W *, const W *);
API int ChangeServiceConfigA(H, D, D, D, const char *, const char *, D *, const char *,
                             const char *, const char *, const char *);
API int ChangeServiceConfigW(H, D, D, D, const W *, const W *, D *, const W *, const W *, const W *,
                             const W *);
API int QueryServiceConfigW(H, Config *, D, D *);
API int GetServiceDisplayNameW(H, const W *, W *, D *);
API int GetServiceKeyNameW(H, const W *, W *, D *);
API int DeleteService(H);
static H manager;
static const W path[] = L"C:\\Inchiki\\job.exe", disabled[] = L"大阪 記録",
               automatic[] = L"自動 試験";
static union {
    Config cfg;
    W area[256];
} buf;
static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int change(H h, D policy, const W *display) {
    return ChangeServiceConfigW(h, ~0u, policy, ~0u, 0, 0, 0, 0, 0, 0, display);
}
static void verify(H h, D start, const W *name) {
    D size = 0, n = 64;
    W value[64];
    CHECK(QueryServiceConfigW(h, &buf.cfg, sizeof buf, &size), 1);
    Config *q = &buf.cfg;
    CHECK(q->start == start && q->error == 1 && q->type == 16 && !q->tag && !q->group &&
              !q->dependencies && same(q->user, L"LocalSystem") && same(q->path, path) &&
              same(q->label, name),
          2);
    CHECK(GetServiceDisplayNameW(manager, NAME, value, &n) && same(value, name), 3);
    n = 64;
    CHECK(GetServiceKeyNameW(manager, name, value, &n) && same(value, NAME), 4);
}
static void state(H h, D expected) {
    for (D i = 0; i < 500; i++) {
        Status s;
        CHECK(QueryServiceStatus(h, &s), 5);
        if (s.state == expected)
            return;
        Sleep(2);
    }
    ExitProcess(6);
}
static void initial(H h) {
    verify(h, 4, L"待機");
    CHECK(!StartServiceW(h, 0, 0) && GetLastError() == 1058, 7);
    CHECK(ChangeServiceConfigA(h, ~0u, 3, ~0u, 0, 0, 0, 0, 0, 0, "\x93\x8c\x8b\x9e"), 8);
    verify(h, 3, L"東京");
    CHECK(StartServiceW(h, 0, 0), 9);
    state(h, 4);
    CHECK(change(h, 4, disabled), 10);
    verify(h, 4, disabled);
    state(h, 4);
    D n = 64;
    W old[64];
    CHECK(!GetServiceKeyNameW(manager, L"東京", old, &n) && GetLastError() == 1060, 11);
    Status s;
    CHECK(ControlService(h, 1, &s), 12);
    state(h, 1);
}
static void denied(H h) {
    verify(h, 4, disabled);
    CHECK(!StartServiceW(h, 0, 0) && GetLastError() == 1058, 13);
    CHECK(!change(h, 1, automatic) && GetLastError() == 87, 14);
    CHECK(!change(h, 2, L"bad\nlabel") && GetLastError() == 87, 15);
    CHECK(!change(h, 2, L"@example.dll,-8") && GetLastError() == 50, 16);
    CHECK(!ChangeServiceConfigW(h, 32, 2, 1, 0, 0, 0, 0, 0, 0, automatic) && GetLastError() == 50,
          17);
    CHECK(!ChangeServiceConfigW(h, 16, 2, 3, 0, 0, 0, 0, 0, 0, automatic) && GetLastError() == 50,
          18);
    CHECK(!ChangeServiceConfigW(h, 16, 2, 1, L"bad.exe", 0, 0, 0, 0, 0, automatic) &&
              GetLastError() == 50,
          19);
    CHECK(change(h, ~0u, 0), 20);
    verify(h, 4, disabled);
    state(h, 1);
}
void start(void) {
    const W *p = GetCommandLineW();
    while (*p && *p != ' ')
        p++;
    CHECK(*p && p[1] && !p[2], 21);
    W mode = p[1];
    D access = mode == 'X' ? 0x10007 : mode == 'D' || mode == 'A' ? 0x37 : mode == 'E' ? 7 : 5;
    manager = OpenSCManagerW(0, 0, mode == 'A' ? 3 : 1);
    CHECK(manager, 22);
    H h = mode == 'A'
              ? CreateServiceW(manager, NAME, L"待機", access, 16, 4, 1, path, 0, 0, 0, 0, 0)
              : OpenServiceW(manager, NAME, access);
    if (mode == 'M') {
        CHECK(!h && GetLastError() == 1060 && CloseServiceHandle(manager), 23);
        mark('M');
        ExitProcess(0);
    }
    CHECK(h, 24);
    mark((char)mode);
    if (mode == 'A')
        initial(h);
    else if (mode == 'D')
        denied(h);
    else if (mode == 'E') {
        verify(h, 4, disabled);
        CHECK(ChangeServiceConfigW(h, 16, 2, 1, 0, 0, 0, 0, 0, 0, automatic), 25);
        verify(h, 2, automatic);
    } else if (mode == 'X') {
        verify(h, 2, automatic);
        CHECK(DeleteService(h), 26);
        CHECK(!change(h, 4, disabled) && GetLastError() == 1072, 27);
    } else {
        CHECK(mode == 'B' || mode == 'R', 28);
        CHECK(!change(h, 3, L"拒否") && GetLastError() == 5, 29);
        verify(h, mode == 'B' ? 2 : 4, mode == 'B' ? automatic : disabled);
        state(h, mode == 'B' ? 4 : 1);
    }
    CHECK(CloseServiceHandle(h) && CloseServiceHandle(manager), 30);
    ExitProcess(0);
}
