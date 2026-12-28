#include "../msipkg/output.h"
typedef struct {
    D count, low, high, attrs;
} Priv;
typedef struct {
    D count, control, low, high, attrs;
} Set;
typedef struct {
    void *sid;
    D attrs;
    D padding;
} Group;
typedef struct {
    D count;
    D padding;
    Group data[20];
} Groups;
_Static_assert(sizeof(Priv) == 16 && sizeof(Set) == 20 && sizeof(Group) == 16, "Win64 token sizes");
API int CreateWellKnownSid(D, const void *, void *, D *);
API int IsValidSid(const void *);
API int IsWellKnownSid(const void *, D);
API int EqualSid(const void *, const void *);
API int OpenProcessToken(Q, D, Q *);
API int GetTokenInformation(Q, D, void *, D, D *);
API int AdjustTokenPrivileges(Q, D, const Priv *, D, Priv *, D *);
API int LookupPrivilegeNameW(const W *, const Q *, W *, D *);
API int LookupPrivilegeValueW(const W *, const W *, Q *);
API int CheckTokenMembership(Q, const void *, D *);
API int PrivilegeCheck(Q, Set *, D *);
API D GetLastError(void);
API Q GetCurrentProcess(void);
static Q query;
static __declspec(align(8)) B buffer[1024];
static void private_checks(Q value, const void *world) {
    Q change = 0, adjust = 0;
    D n = 0, yes = 0;
    CHECK(!OpenProcessToken(GetCurrentProcess(), 0x2, &change) && GetLastError() == 5, 20);
    CHECK(OpenProcessToken(GetCurrentProcess(), 40, &change) && change != query, 21);
    CHECK(OpenProcessToken(GetCurrentProcess(), 32, &adjust), 22);
    CHECK(!GetTokenInformation(adjust, 8, buffer, sizeof buffer, &n) && GetLastError() == 5, 23);
    CHECK(!CheckTokenMembership(query, world, &yes) && GetLastError() == 1349, 24);
    CHECK(GetTokenInformation(query, 2, buffer, sizeof buffer, &n), 25);
    Groups *g = (Groups *)buffer;
    CHECK(g->count == 5 && EqualSid(world, g->data[0].sid) && g->data[0].attrs == 7, 26);
    CHECK(IsWellKnownSid(g->data[4].sid, 67) && g->data[4].attrs == 0x60, 27);
    CHECK(GetTokenInformation(query, 25, buffer, sizeof buffer, &n) &&
              IsWellKnownSid(((Group *)buffer)->sid, 67),
          28);
    CHECK(GetTokenInformation(query, 20, buffer, sizeof buffer, &n) && n == 4 && !*(D *)buffer, 29);
    Priv req = {1, (D)value, (D)(value >> 32), 0}, previous = {0};
    Set test = {1, 1, req.low, req.high, 0};
    CHECK(!AdjustTokenPrivileges(query, 0, &req, 0, 0, 0) && GetLastError() == 5, 30);
    CHECK(!AdjustTokenPrivileges(adjust, 0, &req, 16, &previous, &n) && GetLastError() == 5, 31);
    CHECK(!AdjustTokenPrivileges(change, 0, &req, 15, &previous, &n) && GetLastError() == 122 &&
              n == 16,
          32);
    CHECK(PrivilegeCheck(query, &test, &yes) && yes && test.attrs == 0x80000000u, 33);
    CHECK(AdjustTokenPrivileges(change, 0, &req, 16, &previous, &n) && !GetLastError() && n == 16 &&
              previous.count == 1 && previous.attrs == 3,
          34);
    CHECK(PrivilegeCheck(query, &test, &yes) && !yes && !test.attrs, 35);
    CHECK(AdjustTokenPrivileges(adjust, 0, &previous, 0, 0, 0) && !GetLastError(), 36);
    CHECK(PrivilegeCheck(query, &test, &yes) && yes, 37);
    CHECK(AdjustTokenPrivileges(change, 1, 0, 16, &previous, &n) && !GetLastError() &&
              previous.count == 1 && previous.attrs == 3,
          38);
    Q absent = 0;
    CHECK(LookupPrivilegeValueW(0, L"SeBackupPrivilege", &absent), 39);
    Priv extra = {1, (D)absent, (D)(absent >> 32), 2};
    CHECK(AdjustTokenPrivileges(change, 0, &extra, 0, 0, 0) && GetLastError() == 1300, 40);
    req.attrs = 4;
    CHECK(AdjustTokenPrivileges(change, 0, &req, 16, &previous, &n) && !GetLastError() && n == 4 &&
              !previous.count,
          41);
    CHECK(GetTokenInformation(query, 3, buffer, sizeof buffer, &n) && n == 4 && !*(D *)buffer, 42);
    req.attrs = 2;
    CHECK(AdjustTokenPrivileges(change, 0, &req, 0, 0, 0) && GetLastError() == 1300, 43);
    CHECK(CloseHandle(change) && CloseHandle(adjust), 44);
    CHECK(!GetTokenInformation(adjust, 8, buffer, sizeof buffer, &n) && GetLastError() == 6, 45);
}
void start(void) {
    D n = 0, yes = 0, type = 0;
    CHECK(OpenProcessToken(GetCurrentProcess(), 8, &query), 1);
    CHECK(!GetTokenInformation(query, 1, 0, 0, &n) && GetLastError() == 122 && n > 16 &&
              n <= sizeof buffer,
          2);
    CHECK(GetTokenInformation(query, 1, buffer, n, &n) && IsValidSid(((Group *)buffer)->sid), 3);
    CHECK(GetTokenInformation(query, 8, &type, 4, &n) && n == 4 && type == 1, 4);
    B world[68];
    n = sizeof world;
    CHECK(CreateWellKnownSid(1, 0, world, &n) && CheckTokenMembership(0, world, &yes) && yes, 5);
    Q value = 0;
    CHECK(LookupPrivilegeValueW(0, L"SeChangeNotifyPrivilege", &value), 6);
    W name[96];
    n = 96;
    CHECK(LookupPrivilegeNameW(0, &value, name, &n) && same(name, L"SeChangeNotifyPrivilege"), 7);
    CHECK(!LookupPrivilegeValueW(0, L"InchikiMissingPrivilege", &value) && GetLastError() == 1313,
          8);
    if (private_profile()) {
        CHECK(LookupPrivilegeValueW(0, L"SeChangeNotifyPrivilege", &value), 9);
        private_checks(value, world);
    }
    CHECK(CloseHandle(query), 10);
    append("user=valid type=");
    number(type);
    append(" world=");
    number(yes);
    append(" privilege=");
    number(n);
    finish(0);
}
