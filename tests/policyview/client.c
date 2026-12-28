#include "../msipkg/output.h"
#include "policy.h"
API Q OpenSCManagerW(const W *, const W *, D);
API Q OpenServiceW(Q, const W *, D);
API int StartServiceW(Q, D, const W **);
API int ControlService(Q, D, D *);
API int QueryServiceStatus(Q, D *);
API int CloseServiceHandle(Q);
API void Sleep(D);
static void wait_state(Q h, D state) {
    D s[7];
    for (unsigned i = 0; i < 300; i++) {
        CHECK(QueryServiceStatus(h, s), 32);
        if (s[1] == state)
            return;
        Sleep(2);
    }
    ExitProcess(33);
}
static void controller(Q policy, const void *sid) {
    D n = 0, st[7];
    void **out = 0;
    Q manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 34);
    Q job = OpenServiceW(manager, L"IBoxTest-F64A19D5", 0xb4);
    CHECK(job && StartServiceW(job, 0, 0), 35);
    wait_state(job, 4);
    CHECK(ControlService(job, 4, st) && st[1] == 4, 36);
    CHECK(!LsaEnumerateAccountsWithUserRight(policy, &system_right, &out, &n) && n == 1 &&
              EqualSid(out[0], sid),
          37);
    CHECK(!LsaFreeMemory(out), 38);
    CHECK(ControlService(job, 4, st) && st[1] == 4, 39);
    CHECK(LsaEnumerateAccountsWithUserRight(policy, &system_right, &out, &n) == 0x8000001au, 40);
    CHECK(ControlService(job, 1, st) && st[1] == 3, 41);
    wait_state(job, 1);
    CHECK(CloseServiceHandle(job) && CloseServiceHandle(manager), 42);
}
static void private_test(int pair) {
    Q p = 0, q = 0;
    CHECK(LsaOpenPolicy(0, &attributes, 0x811, &p) == 0xc0000022u && !p, 10);
    CHECK(!LsaOpenPolicy(0, &attributes, 0x801, &p) && p, 11);
    CHECK(!LsaOpenPolicy(0, &attributes, 0x800, &q) && q != p, 12);
    void **out = 0;
    D n = 0;
    CHECK(LsaEnumerateAccountsWithUserRight(q, 0, &out, &n) == 0xc0000022u, 13);
    CHECK(LsaEnumerateAccountsWithUserRight(p, &system_right, &out, &n) == 0x8000001au && !out, 14);
    void *sid = guest_sid(p);
    Unicode *names = 0;
    CHECK(!LsaEnumerateAccountRights(q, sid, &names, &n) && n == 2 &&
              names[0].bytes == login.bytes && same(names[0].p, login.p) &&
              same(names[1].p, L"SeChangeNotifyPrivilege"),
          15);
    CHECK(!LsaFreeMemory(names) && LsaFreeMemory(names) == 0xc000000du, 16);
    CHECK(LsaAddAccountRights(q, sid, &system_right, 1) == 0xc0000022u, 17);
    CHECK(LsaRemoveAccountRights(q, sid, 1, 0, 0) == 0xc0000022u, 18);
    CHECK(!CloseHandle(q) && LsaClose(q) == 0 && LsaClose(q) == 0xc0000008u, 19);
    Unicode unknown = USTR(L"SeIncompleteLogonRight");
    CHECK(LsaEnumerateAccountsWithUserRight(p, &unknown, &out, &n) == 0xc0000060u, 20);
    unknown.bytes--;
    CHECK(LsaEnumerateAccountsWithUserRight(p, &unknown, &out, &n) == 0xc000000du, 21);
    Unicode remote = USTR(L"other");
    CHECK(LsaOpenPolicy(&remote, &attributes, 0x801, &q) == 0xc00000bbu, 22);
    if (pair)
        controller(p, sid);
    CHECK(!LsaClose(p), 23);
}
void start(void) {
    // Compare only the public status conversion on real Windows.
    append("mapped=");
    number(LsaNtStatusToWinError(0xc0000022u));
    append(",");
    number(LsaNtStatusToWinError(0xc0000008u));
    append(",");
    number(LsaNtStatusToWinError(0xc0000060u));
    append(",");
    number(LsaNtStatusToWinError(0x8000001au));
    const W *cmd = GetCommandLineW();
    unsigned n = 0;
    while (cmd[n])
        n++;
    int pair = n >= 8 && same(cmd + n - 8, L" session");
    if (private_profile() || pair)
        private_test(pair);
    finish(0);
}
