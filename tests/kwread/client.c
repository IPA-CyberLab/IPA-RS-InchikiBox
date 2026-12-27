#include "pair.h"
static H signal;
static void receive(H box) {
    CHECK(!RegNotifyChangeKeyValue(box, 1, LastSet, signal, 1), 74);
    CHECK(WaitForSingleObject(signal, 0) == 258, 75);
    CHECK(SetEvent(turn), 76);
    CHECK(!WaitForSingleObject(signal, 4000), 77);
    reset(signal);
}
void start(void) {
    connect();
    H box = branch(ROOT, mailbox), leaf = branch(box, Branch);
    signal = event(0);
    for (U i = 0; i < Cycles; i++) {
        receive(box);
        U type = 0, n = sizeof letter;
        CHECK(!RegQueryValueExW(leaf, EntryName, 0, &type, &letter, &n), 78);
        CHECK(type == 3 && n == sizeof letter && letter.serial == i, 79);
        receive(box);
        CHECK(RegQueryValueExW(leaf, EntryName, 0, 0, 0, 0) == 2, 80);
        CHECK(WriteFile(GetStdHandle(-11), letter.token, sizeof letter.token, &n, 0) &&
                  n == sizeof letter.token,
              81);
    }
    CHECK(!WaitForSingleObject(finished, 4000), 82);
    drop(signal);
    shut(leaf);
    gone(box, Branch);
    shut(box);
    gone(ROOT, mailbox);
    disconnect();
}
