#include "api.h"
static D previous[17], current[17];
static void initial(void) {
    denied();
    void *out = 0;
    CHECK(NetUserGetInfo(0, PERSON, 23, &out) == 2221 && !out, 16);
}
static void verify(D step) {
    D n = 68, cap = 32, use = 0;
    W domain[32], name[32];
    void *out = 0;
    denied();
    if (step == 2 || step == 4) {
        CHECK(NetUserGetInfo(0, PERSON, 0, &out) == 2221 &&
                  NetUserGetInfo(0, ALIAS, 0, &out) == 2221,
              17);
        n = 32;
        CHECK(!LookupAccountSidW(0, step == 2 ? previous : current, name, &n, domain, &cap, &use) &&
                  GetLastError() == 1332,
              18);
        return;
    }
    const W *wanted = step == 1 ? ALIAS : PERSON;
    D *sid = step ? current : previous;
    CHECK(LookupAccountNameW(0, wanted, sid, &n, domain, &cap, &use) && use == 1 && cap == 15, 19);
    CHECK(!NetUserGetInfo(0, wanted, 23, &out), 20);
    User23 *u = out;
    CHECK(equal(wanted, u->name) && EqualSid(sid, u->sid), 21);
    if (step == 1) {
        CHECK(equal(u->full, L"試験利用者") && equal(u->comment, L"注釈") && u->flags == 0x222 &&
                  EqualSid(previous, current),
              22);
    } else {
        CHECK(!*u->full && equal(u->comment, L"無効") && u->flags == 0x202, 23);
        if (step == 3)
            CHECK(!EqualSid(previous, current), 24);
    }
    CHECK(!NetApiBufferFree(out), 25);
    n = cap = 32;
    CHECK(LookupAccountSidW(0, sid, name, &n, domain, &cap, &use) && equal(name, wanted) &&
              use == 1,
          26);
    CHECK(!NetUserGetInfo(0, wanted, 1, &out), 27);
    User1 *item = out;
    CHECK(!item->password && item->priv == 1 && equal(item->name, wanted) && !NetApiBufferFree(out),
          28);
    if (step == 1)
        CHECK(NetUserGetInfo(0, PERSON, 0, &out) == 2221, 29);
}
#include "drive.h"
