// Run only against our test service in a private InchikiBox session.
#include "../services/winsvc.h"
typedef struct {
    D type, start, error;
    W *path, *group;
    D tag;
    W *dependencies, *user, *display;
} Config;
_Static_assert(sizeof(Config) == 64 && __builtin_offsetof(Config, dependencies) == 40,
               "Win64 service config");
API int QueryServiceConfigW(H, Config *, D, D *);
API int QueryServiceConfig2W(H, D, void *, D, D *);
API W *GetCommandLineW(void);
static union {
    Config config;
    W *text;
    unsigned char bytes[520];
} data;
static const W list[] = L"Dnscache\0iphlpsvc\0netprofm\0WinHttpAutoProxySvc\0";
#ifndef FORMATTED_SERVICE
static const W desc[] = L"Local test service with four per-session network services.";
#endif
static int equal(const W *a, const W *b) {
    if (!a)
        return 0;
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
#ifdef SERVICE_COMMAND
#include "../msicommand/command.h"
#else
#define SERVICE_LINE_W L"C:\\Inchiki\\GuestApp\\job.exe"
#endif
#ifdef FORMATTED_SERVICE
#include "../msilocalized/labels.h"
#define SERVICE_DISPLAY display
#else
#define SERVICE_DISPLAY L"InchikiBox Boot Job"
#endif
static int running(void) {
    for (const W *p = GetCommandLineW(); *p; p++)
        if (*p == ' ' && equal(p + 1, L"running"))
            return 1;
    return 0;
}
static void check_config(H job) {
    D n = 0, actual;
    CHECK(!QueryServiceConfigW(job, 0, 0, &n) && GetLastError() == 122 &&
          n >= sizeof(Config) + sizeof(list) && n < sizeof(data), 21);
    data.bytes[n] = 0x75;
    data.bytes[0] = 0x37;
    CHECK(!QueryServiceConfigW(job, &data.config, n-1, &actual) && GetLastError() == 122 &&
          n == actual && data.bytes[0] == 0x37, 22);
    CHECK(QueryServiceConfigW(job, &data.config, n, &actual) && data.bytes[n] == 0x75, 23);
    Config *c = &data.config;
    CHECK(c->type == 16 && c->start == 2 && c->error == 1 && !c->group && !c->tag, 24);
    CHECK(equal(c->display, SERVICE_DISPLAY) && equal(c->user, L"LocalSystem") &&
              equal(c->path, SERVICE_LINE_W),
          25);
    unsigned long long offset = (unsigned long long)c->dependencies -
                                (unsigned long long)data.bytes;
    CHECK(!(offset & 1) && offset >= 64 && offset <= n - sizeof(list), 26);
    for (D i = 0; i < sizeof(list)/sizeof(W); ++i)
        CHECK(c->dependencies[i] == list[i], 27);
    n = 0;
    CHECK(!QueryServiceConfig2W(job, 1, 0, 0, &n) && GetLastError() == 122 &&
          n == 8 + sizeof(desc), 28);
    data.bytes[n] = 0x4e;
    CHECK(QueryServiceConfig2W(job, 1, &data, n, &actual) && data.bytes[n] == 0x4e &&
          equal(data.text, desc), 29);
}
void start(void) {
    H manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 11);
    H job = OpenServiceW(manager, NAME, 5);
    Status status;
    int live = running();
    CHECK(job && QueryServiceStatus(job, &status) && status.type == 16 &&
          status.state == (live ? 4u : 1u), 12);
    check_config(job);
#ifdef FORMATTED_SERVICE
    check_labels(manager, job);
#endif
    if (live) {
        for (const W *p = list; *p; ++p) {
            H dep = OpenServiceW(manager, p, 4);
            CHECK(dep && QueryServiceStatus(dep, &status) && status.type == 32 &&
                  status.state == 4, 13);
            CHECK(CloseServiceHandle(dep), 14);
            while (*p)
                ++p;
        }
    }
    CHECK(CloseServiceHandle(job) && CloseServiceHandle(manager), 15);
    mark(live ? 'R' : 'S');
    ExitProcess(0);
}
