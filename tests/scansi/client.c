// Scoped guest SCM only. The W dispatcher belongs to our own job.exe.
// Do not register this fixture on the reference machine.
#include "../services/winsvc.h"
typedef struct {
    D type, start, failure;
    char *image, *group;
    D tag;
    char *dependencies, *account, *display;
} Config;
_Static_assert(sizeof(Config) == 64 && __builtin_offsetof(Config, display) == 56,
               "Win64 QUERY_SERVICE_CONFIGA");
typedef struct {
    char *text;
} Description;
API W *GetCommandLineW(void);
API H OpenSCManagerA(const char *, const char *, D);
API H OpenServiceA(H, const char *, D);
API H CreateServiceA(H, const char *, const char *, D, D, D, D, const char *, const char *, D *,
                     const char *, const char *, const char *);
API int QueryServiceConfigA(H, Config *, D, D *);
API int QueryServiceConfig2A(H, D, void *, D, D *);
API int ChangeServiceConfig2A(H, D, void *);
API int GetServiceDisplayNameW(H, const W *, W *, D *);
API int GetServiceDisplayNameA(H, const char *, char *, D *);
API int GetServiceKeyNameW(H, const W *, W *, D *);
API int GetServiceKeyNameA(H, const char *, char *, D *);
API int StartServiceA(H, D, const char **);
static const char key[] = "IBoxTest-F64A19D5", image[] = "C:\\Inchiki\\job.exe";
static const char display[] = "\x93\xfa\x96\x7b\x8c\xea Demo", desc[] = "\x93\x8c\x8b\x9e Test";
static const W title[] = L"日本語 Demo";
static int match(const char *a, const char *b) {
    while (*b && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int same(const W *a, const W *b) {
    while (*b && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int mode(const W *verb) {
    for (const W *p = GetCommandLineW(); *p; p++)
        if (*p == ' ' && same(p + 1, verb))
            return 1;
    return 0;
}
static void names(H manager, H service) {
    W w[64];
    char a[64];
    for (D i = 0; i < 64; i++) {
        w[i] = 0x5151;
        a[i] = 'Q';
    }
    D n = 0;
    CHECK(!GetServiceDisplayNameA(manager, key, 0, &n) && GetLastError() == 122 &&
              n == sizeof display - 1,
          11);
    CHECK(!GetServiceDisplayNameA(manager, key, a, &n) && GetLastError() == 122 && a[0] == 'Q' &&
              n == sizeof display - 1,
          12);
    n++;
    CHECK(GetServiceDisplayNameA(manager, "iboxtest-f64a19d5", a, &n) && n == sizeof display - 1 &&
              match(a, display) && a[n + 1] == 'Q',
          13);
    n = sizeof title / 2;
    CHECK(GetServiceDisplayNameW(manager, NAME, w, &n) && n == sizeof title / 2 - 1 &&
              same(w, title) && w[n + 1] == 0x5151,
          14);
    n = 0;
    CHECK(!GetServiceKeyNameW(manager, title, 0, &n) && GetLastError() == 122 &&
              n == sizeof key - 1,
          15);
    n++;
    CHECK(GetServiceKeyNameW(manager, L"日本語 demo", w, &n) && n == sizeof key - 1 &&
              same(w, NAME),
          16);
    n++;
    CHECK(GetServiceKeyNameA(manager, display, a, &n) && n == sizeof key - 1 && match(a, key), 17);
    CHECK(!GetServiceDisplayNameW(service, NAME, w, &n) && GetLastError() == 6, 18);
    CHECK(!GetServiceKeyNameA(manager, "no such label", a, &n) && GetLastError() == 1060, 19);
}
static union {
    Config config;
    Description description;
    unsigned char data[512];
} buf;
static void query(H service) {
    D size = 0, n = 0;
    CHECK(!QueryServiceConfigA(service, 0, 0, &size) && GetLastError() == 122 &&
              size == 64 + sizeof image + sizeof "LocalSystem" + sizeof display,
          21);
    for (D i = 0; i < sizeof buf; i++)
        buf.data[i] = 0x51;
    CHECK(!QueryServiceConfigA(service, &buf.config, size - 1, &n) && GetLastError() == 122 &&
              n == size,
          22);
    for (D i = 0; i < sizeof buf; i++)
        CHECK(buf.data[i] == 0x51, 23);
    CHECK(QueryServiceConfigA(service, &buf.config, size, &n) && buf.data[size] == 0x51, 24);
    Config *c = &buf.config;
    CHECK(c->type == 16 && c->start == 3 && c->failure == 1 && !c->tag && !c->group &&
              !c->dependencies,
          25);
    CHECK(match(c->image, image) && match(c->account, "LocalSystem") && match(c->display, display),
          26);
    CHECK(!QueryServiceConfig2A(service, 1, 0, 0, &n) && GetLastError() == 122 &&
              n == 8 + sizeof desc,
          27);
    size = n;
    buf.data[size] = 0x43;
    CHECK(!QueryServiceConfig2A(service, 1, &buf, size - 1, &n) && n == size &&
              GetLastError() == 122,
          28);
    CHECK(QueryServiceConfig2A(service, 1, &buf, size, &n) && buf.data[size] == 0x43 &&
              match(buf.description.text, desc),
          29);
}
static void await_state(H service, D target) {
    for (D i = 0; i < 200; i++) {
        Status s;
        CHECK(QueryServiceStatus(service, &s), 41);
        if (s.state == target)
            return;
        Sleep(2);
    }
    ExitProcess(42);
}
void start(void) {
    int add = mode(L"add"), run = mode(L"run");
    CHECK(add || run || mode(L"read") || mode(L"absent") || mode(L"group"), 1);
    H m = OpenSCManagerA(0, 0, add ? 3 : 1);
    CHECK(m, 2);
    if (mode(L"group")) {
        char name[32];
        D n = sizeof name;
        CHECK(GetServiceDisplayNameA(m, "MSISERVER", name, &n) && match(name, "msiserver"), 3);
        H shared = OpenServiceA(m, name, 5);
        Status s;
        CHECK(shared && QueryServiceStatus(shared, &s) && s.state == 4 && s.type == 32, 4);
        CHECK(CloseServiceHandle(shared) && CloseServiceHandle(m), 5);
        mark('G');
        ExitProcess(0);
    }
    if (mode(L"absent")) {
        D n = 0;
        CHECK(!GetServiceDisplayNameA(m, key, 0, &n) && GetLastError() == 1060, 6);
        CHECK(!OpenServiceA(m, key, 4) && GetLastError() == 1060, 7);
        CHECK(CloseServiceHandle(m), 8);
        mark('N');
        ExitProcess(0);
    }
    Description value = {(char *)desc};
    if (add) {
        CHECK(!CreateServiceA(m, key, display, 7, 16, 3, 1, "C:\\Inchiki\\other.exe", 0, 0, 0, 0,
                              0) &&
                  GetLastError() == 2,
              9);
        H f = CreateServiceA(m, key, display, 7, 16, 3, 1, image, 0, 0, 0, 0, 0);
        CHECK(f && ChangeServiceConfig2A(f, 1, &value) && CloseServiceHandle(f), 10);
    }
    H reader = OpenServiceW(m, NAME, 4);
    D n = 0;
    CHECK(reader && !QueryServiceConfigA(reader, 0, 0, &n) && GetLastError() == 5, 30);
    CHECK(!ChangeServiceConfig2A(reader, 1, &value) && GetLastError() == 5, 31);
    CHECK(!StartServiceA(reader, 0, 0) && GetLastError() == 5, 32);
    H service = OpenServiceA(m, "iboxtest-f64a19d5", run ? 0xb5 : 5);
    CHECK(service, 33);
    names(m, service);
    query(service);
    CHECK(CloseServiceHandle(m), 34);
    CHECK(!GetServiceDisplayNameA(m, key, 0, &n) && GetLastError() == 6, 35);
    if (run) {
        mark('C');
        CHECK(StartServiceA(service, 0, 0), 36);
        await_state(reader, 4);
        Status s;
        CHECK(ControlService(service, 4, &s) && s.state == 4, 37);
        CHECK(ControlService(service, 1, &s) && s.state == 3, 38);
        await_state(reader, 1);
    } else
        mark(add ? 'A' : 'Q');
    CHECK(CloseServiceHandle(reader) && CloseServiceHandle(service), 39);
    ExitProcess(0);
}
