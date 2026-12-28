#include "../adscall/api.h"
static Ads *bound;
static void change(D step) {
    if (!step) {
        const W *team[] = {TEAM, L"利用者試験"};
        CHECK(!CoInitializeEx(0, 0), 41);
        CHECK(!NetLocalGroupAdd(0, 1, team, 0) && !NetUserAdd(0, 1, &add, 0), 42);
        CHECK(!ADsGetObject(TARGET, &group, &bound) && bound, 43);
    } else if (step == 1) {
        W *p = SysAllocString(USERPATH);
        CHECK(p && !bound->m->insert(bound, p) && bound->m->insert(bound, p) == 0x80070562, 44);
        SysFreeString(p);
    } else if (step == 2) {
        const W *renamed = ALIAS;
        CHECK(!NetUserSetInfo(0, PERSON, 0, &renamed, 0), 45);
    } else if (step == 3) {
        W *p = SysAllocString(ALT);
        CHECK(p && !bound->m->erase(bound, p) && bound->m->erase(bound, p) == 0x80070561, 46);
        SysFreeString(p);
        CHECK(!NetUserDel(0, ALIAS) && !NetUserAdd(0, 1, &add, 0), 47);
    } else {
        CHECK(!NetUserDel(0, PERSON) && !NetLocalGroupDel(0, TEAM), 48);
        CHECK(bound->m->refresh(bound) == 0x80005004 && !bound->m->release(bound), 49);
        CoUninitialize();
    }
}
#include "../useredit/runner.h"
