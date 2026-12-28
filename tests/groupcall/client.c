#include "api.h"
static D saved[17], principal[17], oldMember[17];
static void protected_group(void) {
    CHECK(NetLocalGroupAdd(0, 1, &team, 0) == 5 && NetLocalGroupDel(0, TEAM) == 5, 41);
    CHECK(NetGroupAddUser(0, GLOBAL, L"Guest") == 5 && NetGroupDelUser(0, GLOBAL, L"Guest") == 5,
          42);
    CHECK(NetLocalGroupAddMembers(0, TEAM, 3, both, 1) == 5 &&
              NetLocalGroupDelMembers(0, TEAM, 3, both, 1) == 5,
          43);
}
static void initial(void) {
    void *out = 0;
    protected_group();
    CHECK(NetLocalGroupGetInfo(0, TEAM, 1, &out) == 2220 && !out, 44);
}
static void verify(D step) {
    protected_group();
    D got = 77, total = 77;
    void *out = 0;
    const W *label = step == 0 ? TEAM : CHANGED;
    if (step == 4) {
        CHECK(NetLocalGroupGetInfo(0, label, 1, &out) == 2220, 45);
        D n = 32, c = 32, t = 0;
        W name[32], prefix[32];
        CHECK(!LookupAccountSidW(0, saved, name, &n, prefix, &c, &t) && GetLastError() == 1332, 46);
        return;
    }
    lookup(label, step ? principal : saved, 4);
    if (step)
        CHECK(EqualSid(saved, principal) && NetLocalGroupGetInfo(0, TEAM, 0, &out) == 2220, 47);
    CHECK(!NetLocalGroupGetInfo(0, label, 1, &out), 48);
    Group1 *one = out;
    CHECK(equal(one->name, label) && equal(one->comment, step ? L"変更" : L"検査") &&
              !NetApiBufferFree(out),
          49);
    out = 0;
    Resume pos = 0;
    CHECK(!NetLocalGroupGetMembers(0, label, 2, &out, ~0u, &got, &total, &pos) && !pos, 50);
    D expect = step == 0 ? 0 : step == 1 ? 2 : 1;
    CHECK(got == expect && total == got && !!out == !!got, 51);
    if (got) {
        Member2 *list = out;
        lookup(L"Guest", principal, 1);
        CHECK(EqualSid(list[0].sid, principal) && list[0].use == 1 && list[0].name[15] == '\\' &&
                  equal(list[0].name + 16, L"Guest"),
              52);
        if (got == 2) {
            lookup(PERSON, oldMember, 1);
            CHECK(EqualSid(list[1].sid, oldMember) && list[1].use == 1 &&
                      equal(list[1].name + 16, PERSON),
                  53);
        }
        CHECK(!NetApiBufferFree(out), 54);
    }
    out = 0;
    CHECK(!NetUserGetLocalGroups(0, PERSON, 0, 0, &out, ~0u, &got, &total), 55);
    CHECK(got == (step == 1) && total == got && !!out == !!got, 56);
    if (got)
        CHECK(equal(*(const W **)out, label) && !NetApiBufferFree(out), 57);
    if (step == 1) {
        CHECK(NetLocalGroupGetMembers(0, label, 0, &out, 36, &got, &total, &pos) == 234 &&
                  pos == 1 && got == 1 && total == 2 && !NetApiBufferFree(out),
              58);
        CHECK(!NetLocalGroupGetMembers(0, label, 0, &out, 36, &got, &total, &pos) && !pos &&
                  got == 1 && total == 1 && EqualSid(*(void **)out, oldMember) &&
                  !NetApiBufferFree(out),
              59);
    }
    if (step == 3) {
        lookup(PERSON, principal, 1);
        CHECK(!EqualSid(oldMember, principal), 39);
    }
}
#include "../usercall/drive.h"
