#include "api.h"
static Ads *bound, *user;
static W canonical[64] = L"WinNT://";
static void initial(void) {
    Ads *r = 0;
    CHECK(ADsGetObject(USERPATH, &base, &r) == 0x800401f0 && !r, 1);
    CHECK(!CoInitializeEx(0, 2), 2);
    CHECK(ADsGetObject(L"LDAP://remote", &base, &r) == 0x80005000 && !r, 3);
    CHECK(ADsGetObject(L"WinNT://peer/Guest", &base, &r) == 0x80005003 && !r, 4);
    CHECK(ADsGetObject(L"WinNT://./Guest,user", &group, &r) == 0x80004002 && !r, 5);
    CHECK(ADsGetObject(L"WinNT://./Guest,group", &base, &r) == 0x80005004 && !r, 6);
    CHECK(ADsGetObject(TARGET, &group, &r) == 0x80005004 && !r, 7);
    D n = 32;
    CHECK(GetComputerNameW(canonical + 8, &n) && n == 15, 8);
    canonical[23] = '/';
    const W *guest = L"Guest,user";
    for (D i = 0; i < 11; i++)
        canonical[24 + i] = guest[i];
    CHECK(!ADsGetObject(canonical, &base, &r) && r && r->m->release(r) == 0, 9);
}
static void check_info(void) {
    Ads *q = 0;
    W *p = 0;
    CHECK(!bound->m->query(bound, &base, &q) && q == bound && q->m->release(q) == 1, 10);
    CHECK(!bound->m->name(bound, &p), 11);
    text(p, TEAM);
    CHECK(!bound->m->class_name(bound, &p), 12);
    text(p, L"Group");
    CHECK(!bound->m->description(bound, &p), 13);
    text(p, L"利用者試験");
    canonical[23] = 0;
    CHECK(!bound->m->parent(bound, &p), 14);
    text(p, canonical);
    CHECK(!bound->m->path(bound, &p), 15);
    canonical[23] = '/';
    const W *title = TEAM;
    for (D i = 0; i < 4; i++)
        canonical[24 + i] = title[i];
    text(p, canonical);
    CHECK(bound->m->guid(bound, &p) == 0x80005006 && bound->m->update(bound) == 0x80004001, 16);
    W *field = SysAllocString(L"Name");
    Result v = {0};
    CHECK(field && !bound->m->get(bound, field, &v) && v.type == 8 && equal(v.text, TEAM), 17);
    SysFreeString(field);
    CHECK(!VariantClear(&v), 18);
    D id = 0, count = 1;
    const W *key = L"Class";
    Params params = {0};
    CHECK(!bound->m->count(bound, &count) && !count, 19);
    CHECK(!bound->m->ids(bound, &zero_id, &key, 1, 0, &id) && id, 20);
    CHECK(!bound->m->invoke(bound, id, &zero_id, 0, 2, &params, &v, 0, 0) && v.type == 8 &&
              equal(v.text, L"Group"),
          21);
    CHECK(!VariantClear(&v), 22);
}
static void verify(D step) {
    if (!step) {
        CHECK(!ADsGetObject(TARGET, &group, &bound) && bound, 23);
        CHECK(!ADsGetObject(USERPATH, &base, &user) && user, 24);
        check_info();
    }
    if (step == 4) {
        CHECK(bound->m->refresh(bound) == 0x80005004 && !bound->m->release(bound), 25);
        CHECK(user->m->refresh(user) == 0x80005004 && !user->m->release(user), 26);
        CoUninitialize();
        return;
    }
    if (step == 3) {
        CHECK(user->m->refresh(user) == 0x80005004 && !user->m->release(user), 27);
        CHECK(!ADsGetObject(USERPATH, &base, &user) && user, 28);
    }
    W *n;
    CHECK(!user->m->name(user, &n), 29);
    text(n, step == 2 ? ALIAS : PERSON);
    W *key = SysAllocString(step == 2 ? ALT : USERPATH), yes = 0x22;
    CHECK(key && !bound->m->member(bound, key, &yes) &&
              yes == ((step == 1 || step == 2) ? 0xffff : 0),
          30);
    CHECK(bound->m->insert(bound, key) == 0x80070005 && bound->m->erase(bound, key) == 0x80070005,
          31);
    SysFreeString(key);
}
#include "../usercall/drive.h"
