#include "../kwread/pair.h"
static void wait_for_reader(void) {
    CHECK(!WaitForSingleObject(turn, 4000), 83);
}
void start(void) {
    connect();
    H leaf = 0;
    for (U i = 0; i < Cycles; i++) {
        letter.serial = i;
        U total = 0;
        while (total < sizeof letter.token) {
            U n = 0;
            CHECK(ReadFile(GetStdHandle(-10), letter.token + total, sizeof letter.token - total, &n,
                           0) &&
                      n,
                  84);
            total += n;
        }
        wait_for_reader();
        if (!leaf) {
            H box;
            CHECK(!RegOpenKeyExW(ROOT, mailbox, 0, 8, &box), 85);
            CHECK(!RegOpenKeyExW(box, Branch, 0, 2, &leaf), 86);
            shut(box);
        }
        CHECK(!RegSetValueExW(leaf, EntryName, 0, 3, &letter, sizeof letter), 87);
        wait_for_reader();
        CHECK(!RegDeleteValueW(leaf, EntryName), 88);
    }
    shut(leaf);
    CHECK(SetEvent(finished), 89);
    disconnect();
}
