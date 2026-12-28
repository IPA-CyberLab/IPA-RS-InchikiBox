// Uses only the scoped InchikiBox test SCM. Never run against a host SCM.
#include "../services/winsvc.h"
typedef struct {
    D type, start, error;
    W *path, *group;
    D tag;
    W *dependencies, *user, *label;
} Config;
_Static_assert(sizeof(Config) == 64 && __builtin_offsetof(Config, label) == 56,
               "Win64 service config");
API int QueryServiceConfigW(H, Config *, D, D *);
API H CreateServiceW(H, const W *, const W *, D, D, D, D, const W *, const W *, D *, const W *,
                     const W *, const W *);
API int DeleteService(H);
API W *GetCommandLineW(void);
static const W path[] = L"C:\\Inchiki\\job.exe", display[] = L"常駐 試験";
static int same(const W *a, const W *b) {
    while (*b && *b == *a) {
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
static union {
    Config c;
    unsigned char data[512];
} buf;
static void verify(H job) {
    Status status;
    CHECK(QueryServiceStatus(job, &status) && status.type == 16 && status.state == 1, 21);
    D size = 0, again = 0;
    CHECK(!QueryServiceConfigW(job, 0, 0, &size) && GetLastError() == 122 && size >= 64 &&
              size < sizeof(buf),
          22);
    for (D i = 0; i < sizeof(buf); i++)
        buf.data[i] = 0x52;
    CHECK(!QueryServiceConfigW(job, &buf.c, size - 1, &again) && GetLastError() == 122 &&
              again == size,
          23);
    for (D i = 0; i < sizeof(buf); i++)
        CHECK(buf.data[i] == 0x52, 24);
    CHECK(QueryServiceConfigW(job, &buf.c, size, &again) && buf.data[size] == 0x52, 25);
    const Config *c = &buf.c;
    CHECK(c->type == 16 && c->start == 2 && c->error == 1 && !c->tag, 26);
    CHECK(!c->dependencies && !c->group && same(c->user, L"LocalSystem"), 27);
    CHECK(same(c->path, path) && same(c->label, display), 28);
}
static H create(H m, const W *image) {
    return CreateServiceW(m, NAME, display, 5, 16, 2, 1, image, 0, 0, 0, 0, 0);
}
void start(void) {
    int add = mode(L"add"), drop = mode(L"delete") || mode(L"leave");
    H m = OpenSCManagerW(0, 0, add ? 3 : 1);
    CHECK(m, 1);
    if (add) {
        CHECK(!create(m, L"C:\\Inchiki\\other.exe") && GetLastError() == 2, 2);
        H newjob = create(m, path);
        CHECK(newjob, 3);
        verify(newjob);
        CHECK(!create(m, path) && GetLastError() == 1073, 4);
        CHECK(CloseServiceHandle(newjob), 5);
    }
    if (mode(L"absent")) {
        CHECK(!OpenServiceW(m, NAME, 5) && GetLastError() == 1060, 6);
        CHECK(CloseServiceHandle(m), 7);
        mark('N');
        ExitProcess(0);
    }
    H reader = OpenServiceW(m, L"iboxtest-f64a19d5", 4);
    D need = 0;
    CHECK(reader && !QueryServiceConfigW(reader, 0, 0, &need) && GetLastError() == 5, 8);
    H job = OpenServiceW(m, NAME, drop ? 0x10005 : 5);
    CHECK(job, 9);
    verify(job);
    CHECK(!StartServiceW(job, 0, 0) && GetLastError() == 5, 10);
    if (drop) {
        CHECK(DeleteService(job), 11);
        CHECK(!OpenServiceW(m, NAME, 4) && GetLastError() == 1072, 12);
        verify(job);
        if (mode(L"leave")) {
            mark('L');
            ExitProcess(0);
        }
    } else {
        CHECK(!DeleteService(job) && GetLastError() == 5, 13);
    }
    CHECK(CloseServiceHandle(job), 14);
    CHECK(!QueryServiceConfigW(job, 0, 0, &need) && GetLastError() == 6, 15);
    if (drop)
        CHECK(!OpenServiceW(m, NAME, 4) && GetLastError() == 1072, 16);
    CHECK(CloseServiceHandle(reader), 17);
    if (drop)
        CHECK(!OpenServiceW(m, NAME, 4) && GetLastError() == 1060, 18);
    CHECK(CloseServiceHandle(m), 19);
    mark(add ? 'A' : drop ? 'D' : 'Q');
    ExitProcess(0);
}
