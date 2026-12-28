#include "../msipkg/output.h"
API D NetGetJoinInformation(const W *, W **, D *);
API D NetWkstaGetInfo(const W *, D, void **);
API D DsGetDcNameW(const W *, const W *, const void *, const W *, D, void **);
API D NetApiBufferFree(void *);
API int GetComputerNameW(W *, D *);
typedef struct {
    D platform;
    W *host, *group;
    D major, minor;
    W *lan;
} Workstation;
_Static_assert(sizeof(Workstation) == 40 && __builtin_offsetof(Workstation, major) == 24,
               "WKSTA_INFO_101");
static void local_only(void) {
    W host[32] = {0};
    D count = 32, join = 0;
    W *workgroup = 0;
    CHECK(GetComputerNameW(host, &count) && count == 15, 10);
    CHECK(!NetGetJoinInformation(host, &workgroup, &join) && join == 2 &&
              same(workgroup, L"WORKGROUP"),
          11);
    void *p = 0;
    CHECK(!NetWkstaGetInfo(L".", 101, &p), 12);
    Workstation *w = p;
    CHECK(w && w->major == 10 && w->minor == 0 && same(w->group, workgroup) &&
              same(w->host, host) && w->lan && !*w->lan,
          13);
    CHECK(!NetApiBufferFree(workgroup) && !NetApiBufferFree(p), 14);
    CHECK(NetWkstaGetInfo(0, 102, &p) == 5 && NetWkstaGetInfo(0, 99, &p) == 124, 15);
    CHECK(NetGetJoinInformation(L"outside", &workgroup, &join) == 50, 16);
    p = 0;
    CHECK(DsGetDcNameW(0, 0, 0, 0, 0, &p) == 1355 && !p, 17);
    CHECK(DsGetDcNameW(host, L"test.invalid", 0, 0, 0x40020010, &p) == 1355 && !p, 18);
    CHECK(DsGetDcNameW(0, L"bad..name", 0, 0, 0, &p) == 1212, 19);
    CHECK(DsGetDcNameW(0, L"test.invalid", 0, 0, 0x10000, &p) == 1212, 20);
    static const D flags[] = {2,       0x04000000 | 0x80000, 0xc0,  0x480, 0x440,
                              0x30000, 0xc0000000,           0x2020};
    for (D i = 0; i < sizeof(flags) / sizeof(*flags); i++)
        CHECK(DsGetDcNameW(0, 0, 0, 0, flags[i], &p) == 1004, 21);
    CHECK(DsGetDcNameW(0, 0, 0, L"lab", 0x40000, &p) == 1004, 22);
    CHECK(DsGetDcNameW(0, 0, 0, 0, 0, 0) == 87, 23);
    CHECK(DsGetDcNameW(L"outside", 0, 0, 0, 0, &p) == 50 && !p, 24);
}
void start(void) {
    W *group = 0;
    D state = 0;
    void *p = 0;
    D join = NetGetJoinInformation(0, &group, &state);
    if (!join) {
        CHECK(group && state <= 3 && !NetApiBufferFree(group), 1);
    }
    D info = NetWkstaGetInfo(0, 100, &p);
    if (!info) {
        Workstation *w = p;
        CHECK(w && w->platform == 500 && w->host && *w->host && w->group && w->major >= 6, 2);
        CHECK(!NetApiBufferFree(p), 3);
    }
    if (private_profile())
        local_only();
    append("join=");
    number(join);
    append(" workstation=");
    number(info);
    finish(0);
}
