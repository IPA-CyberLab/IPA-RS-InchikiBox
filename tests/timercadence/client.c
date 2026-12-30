// Never demand an exact tick count. Drain any callbacks already owed
// at cancellation and check for new ticks only after a blocking join.
#include "../timerqueue/api.h"
API int ReleaseSemaphore(H, int, int *);
static H pulse, done;
static CALLBACK void expire(H cookie, unsigned char fired) {
    CHECK((cookie == pulse || cookie == done) && fired == 1, 20);
    CHECK(ReleaseSemaphore(cookie, 1, 0), 21);
}
static void drain(H token) {
    U n = 0;
    while (!WaitForSingleObject(token, 0))
        CHECK(++n < 4096, 22);
    note(WaitForSingleObject(token, 45));
}
void start(void) {
    H q = CreateTimerQueue(), t = 0, other = 0;
    pulse = CreateSemaphoreW(0, 0, 4096, 0);
    done = CreateSemaphoreW(0, 0, 4096, 0);
    CHECK(q && pulse && done, 23);
    CHECK(CreateTimerQueueTimer(&t, q, expire, pulse, 60000, 0, 0), 24);
    CHECK(CreateTimerQueueTimer(&other, 0, expire, done, 60000, 0, 0), 25);
    note(!!ChangeTimerQueueTimer(q, t, 1, 12));
    for (U i = 0; i < 3; i++)
        note(WaitForSingleObject(pulse, 3000));
    note(!!DeleteTimerQueueTimer(q, t, JOIN));
    drain(pulse);
    CHECK(CreateTimerQueueTimer(&t, q, expire, pulse, 0, 12, 0), 26);
    for (U i = 0; i < 3; i++)
        note(WaitForSingleObject(pulse, 3000));
    note(!!DeleteTimerQueueEx(q, JOIN));
    drain(pulse);
    note(!!ChangeTimerQueueTimer(0, other, 1, 0));
    note(WaitForSingleObject(done, 3000));
    note(!!DeleteTimerQueueTimer(0, other, JOIN));
    note(WaitForSingleObject(done, 0));
    drop(pulse);
    drop(done);
    finish();
}
