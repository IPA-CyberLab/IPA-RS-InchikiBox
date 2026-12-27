#include "../fwlisten/pair.h"
static void next(void) {
    CHECK(WaitForSingleObject(turn, 4000) == 0, 73);
}
void start(void) {
    begin_pair();
    for (U i = 0; i < Cycles; i++) {
        card.serial = i;
        U total = 0, n = 0;
        while (total < sizeof card.token) {
            CHECK(
                ReadFile(GetStdHandle(-10), card.token + total, sizeof card.token - total, &n, 0) &&
                    n,
                74);
            total += n;
        }
        H h = create(OUTSIDE);
        CHECK(WriteFile(h, &card, sizeof card, &n, 0) && n == sizeof card && FlushFileBuffers(h),
              75);
        drop(h);
        next();
        move(OUTSIDE, A);
        next();
        move(A, B);
        next();
        erase(B);
    }
    drop(turn);
    ExitProcess(0);
}
