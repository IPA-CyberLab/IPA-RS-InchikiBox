#include "../groupcall/api.h"
static void change(D step) {
    D sid[17];
    const W *edit;
    const W *bad[] = {PERSON, L"missing"};
    const W *repeated[] = {PERSON, PERSON};
    const W *builtin = L"BUILTIN\\Guests";
    const W *title = PERSON;
    const void *list[] = {sid};
    switch (step) {
    case 0:
        CHECK(NetLocalGroupAdd(L"remote", 1, &team, 0) == 50, 1);
        CHECK(NetLocalGroupAdd(0, 2, &team, 0) == 124, 2);
        CHECK(NetLocalGroupDel(0, L"Administrators") == 5, 3);
        CHECK(NetLocalGroupAdd(0, 0, &title, 0) == 0 && NetUserAdd(0, 1, &add, 0) == 2223, 4);
        CHECK(!NetLocalGroupDel(0, title) && !NetUserAdd(0, 1, &add, 0), 5);
        CHECK(NetLocalGroupAdd(0, 0, &title, 0) == 2224, 6);
        CHECK(!NetLocalGroupAdd(0, 1, &team, 0) && NetLocalGroupAdd(0, 1, &team, 0) == 2223, 7);
        CHECK(NetLocalGroupAddMembers(0, TEAM, 3, bad, 2) == 1387, 8);
        CHECK(NetLocalGroupAddMembers(0, TEAM, 3, &builtin, 1) == 1388, 9);
        CHECK(NetLocalGroupAddMembers(0, TEAM, 3, repeated, 2) == 1378, 10);
        CHECK(NetLocalGroupAddMembers(0, TEAM, 3, both, 0) == 87 &&
                  NetLocalGroupAddMembers(0, TEAM, 3, both, ~0u) == 87,
              11);
        CHECK(NetGroupAddUser(0, TEAM, PERSON) == 2220 &&
                  NetGroupDelUser(0, GLOBAL, L"Absent") == 2221,
              12);
        break;
    case 1:
        edit = CHANGED;
        CHECK(NetLocalGroupSetInfo(0, TEAM, 0, &title, 0) == 2224 &&
                  !NetLocalGroupSetInfo(0, TEAM, 0, &edit, 0),
              13);
        edit = L"変更";
        CHECK(!NetLocalGroupSetInfo(0, CHANGED, 1002, &edit, 0), 14);
        CHECK(!NetLocalGroupAddMembers(0, CHANGED, 3, both, 2), 15);
        CHECK(NetLocalGroupAddMembers(0, CHANGED, 3, both, 2) == 1378, 16);
        break;
    case 2:
        lookup(PERSON, sid, 1);
        CHECK(!NetLocalGroupDelMembers(0, CHANGED, 0, list, 1), 17);
        CHECK(NetLocalGroupDelMembers(0, CHANGED, 3, both, 2) == 1377, 18);
        CHECK(NetLocalGroupAddMembers(0, CHANGED, 3, both, 2) == 1378, 19);
        break;
    case 3:
        lookup(PERSON, sid, 1);
        CHECK(!NetLocalGroupAddMembers(0, CHANGED, 0, list, 1), 20);
        CHECK(!NetUserDel(0, PERSON) && !NetUserAdd(0, 1, &add, 0), 21);
        CHECK(NetLocalGroupAddMembers(0, CHANGED, 0, list, 1) == 1387, 22);
        break;
    case 4:
        CHECK(!NetLocalGroupDelMembers(0, CHANGED, 3, both, 1), 23);
        CHECK(NetLocalGroupDelMembers(0, CHANGED, 3, both, 1) == 1377, 24);
        CHECK(!NetLocalGroupDel(0, CHANGED) && NetLocalGroupDel(0, CHANGED) == 2220, 25);
        CHECK(!NetUserDel(0, PERSON), 26);
        break;
    }
}
#include "../useredit/runner.h"
