#include "../exwrite/api.h"
static Overlap part[4];
static U receipts[4];
static void receipt(U code, U n, Overlap *o) {
    CHECK(o >= part && o < part + 4, 50);
    U at = o - part;
    CHECK(!receipts[at] && !code && n == 2 && GetCurrentThreadId() == issuer, 51);
    receipts[at] = n;
    calls++;
}
void start(void) {
    begin(1);
    for (U i = 0; i < 4; i++) {
        part[i].offset = (3 - i) * 2;
        CHECK(WriteFileEx(file, &"AABBCCDD"[2 * i], 2, &part[i], receipt), 52);
    }
    note(calls);
    drain(4);
    for (U i = 0; i < 4; i++) {
        note(receipts[i]);
        report(&part[i]);
    }
    receive_at(0, 8);
    location();
    done();
}
