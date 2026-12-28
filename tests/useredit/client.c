#include "../usercall/api.h"
static void change(D step) {
    switch (step) {
    case 0: {
        D param = 99;
        add.priv = 2;
        CHECK(NetUserAdd(0, 1, &add, &param) == 87 && param == 5, 1);
        add.priv = 1;
        add.flags = 0x200;
        CHECK(NetUserAdd(0, 1, &add, 0) == 50, 2);
        add.flags = 0x202;
        add.name = L"Guest";
        CHECK(NetUserAdd(0, 1, &add, 0) == 2224 && NetUserDel(0, L"Guest") == 5, 3);
        add.name = L"Users";
        CHECK(NetUserAdd(0, 1, &add, 0) == 2223, 4);
        add.name = L".\\other";
        CHECK(NetUserAdd(0, 1, &add, 0) == 2202, 5);
        add.name = PERSON;
        CHECK(!NetUserAdd(0, 1, &add, 0) && NetUserAdd(0, 1, &add, 0) == 2224, 6);
        break;
    }
    case 1: {
        const W *s = L"注釈";
        CHECK(!NetUserSetInfo(0, L"user日本", 1007, &s, 0), 7);
        s = L"試験利用者";
        CHECK(!NetUserSetInfo(0, PERSON, 1011, &s, 0), 8);
        D flags = 0x222;
        CHECK(!NetUserSetInfo(0, PERSON, 1008, &flags, 0), 9);
        flags = 0x200;
        CHECK(NetUserSetInfo(0, PERSON, 1008, &flags, 0) == 50, 10);
        s = L"Guest";
        CHECK(NetUserSetInfo(0, PERSON, 0, &s, 0) == 2224, 11);
        s = ALIAS;
        CHECK(!NetUserSetInfo(0, PERSON, 0, &s, 0), 12);
        break;
    }
    case 2:
        CHECK(!NetUserDel(0, ALIAS) && NetUserDel(0, ALIAS) == 2221, 13);
        break;
    case 3:
        CHECK(!NetUserAdd(0, 1, &add, 0), 14);
        break;
    case 4:
        CHECK(!NetUserDel(0, PERSON), 15);
        break;
    }
}
#include "runner.h"
