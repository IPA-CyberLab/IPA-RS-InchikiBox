// Local profile only. Verify overlapping callbacks, synchronous queue
// deletion, retiming inside a callback and reuse of all bounded slots.
#include "../timerqueue/api.h"
API int ReleaseSemaphore(H, int, int *);
static H group, token, reached, gate, done, start_helper, removed;
static volatile U tick;
static void output(char ch) {
    U n = 0;
    CHECK(WriteFile(GetStdHandle(-11), &ch, 1, &n, 0) && n == 1, 17);
}
static CALLBACK void held(H arg, unsigned char fired) {
    CHECK(arg == &gate && fired == 1, 18);
    CHECK(ReleaseSemaphore(reached, 1, 0), 19);
    CHECK(!WaitForSingleObject(gate, 3000), 20);
    CHECK(ReleaseSemaphore(done, 1, 0), 21);
}
static U open_gate(H arg) {
    CHECK(arg == &gate && !WaitForSingleObject(start_helper, 3000), 22);
    SleepEx(20, 0);
    CHECK(SetEvent(gate), 23);
    return 0;
}
static CALLBACK void change(H arg, unsigned char fired) {
    CHECK(arg == &token && fired && tick < 2, 24);
    tick++;
    if (tick == 1) {
        CHECK(!DeleteTimerQueueTimer(group, token, JOIN) && GetLastError() == 1131, 25);
        CHECK(!DeleteTimerQueueEx(group, JOIN) && GetLastError() == 1131, 26);
        CHECK(ChangeTimerQueueTimer(group, token, 2, 0), 27);
    } else {
        CHECK(!DeleteTimerQueueTimer(group, token, removed) && GetLastError() == 997, 28);
        CHECK(WaitForSingleObject(removed, 0) == 258, 29);
    }
}
void start(void) {
    reached = CreateSemaphoreW(0, 0, 2, 0);
    done = CreateSemaphoreW(0, 0, 2, 0);
    gate = CreateEventW(0, 1, 0, 0);
    start_helper = mark(0);
    removed = mark(0);
    group = CreateTimerQueue();
    H second = CreateTimerQueue(), t = 0, peer = 0;
    CHECK(group && second && reached && done && gate, 30);
    CHECK(CreateTimerQueueTimer(&t, group, held, &gate, 60000, 0, 0), 31);
    CHECK(!ChangeTimerQueueTimer(second, t, 0, 0) && GetLastError() == 6, 32);
    CHECK(!DeleteTimerQueueTimer(0, t, JOIN) && GetLastError() == 6, 33);
    CHECK(!DeleteTimerQueueTimer(group, t, reached) && GetLastError() == 6, 34);
    CHECK(!DeleteTimerQueueEx(group, reached) && GetLastError() == 6, 35);
    CHECK(ChangeTimerQueueTimer(group, t, 0, 0), 36);
    CHECK(CreateTimerQueueTimer(&peer, group, held, &gate, 0, 0, Once), 37);
    CHECK(!WaitForSingleObject(reached, 3000) && !WaitForSingleObject(reached, 3000), 38);
    CHECK(!DeleteTimerQueueTimer(group, t, removed) && GetLastError() == 997, 39);
    CHECK(WaitForSingleObject(removed, 0) == 258, 40);
    H helper = CreateThread(0, 0, open_gate, &gate, 0, 0);
    CHECK(helper && SetEvent(start_helper), 41);
    CHECK(DeleteTimerQueueEx(group, JOIN), 42);
    CHECK(!WaitForSingleObject(done, 0) && !WaitForSingleObject(done, 0), 43);
    CHECK(!WaitForSingleObject(removed, 0) && !WaitForSingleObject(helper, 3000), 44);
    drop(helper);
    output('J');
    group = second;
    CHECK(!CreateTimerQueueTimer(&token, group, change, &token, 1, 1, Once) &&
              GetLastError() == 87 && !token,
          45);
    CHECK(!CreateTimerQueueTimer(&token, group, change, &token, 1, 0, 32) && GetLastError() == 50 &&
              !token,
          46);
    CHECK(!CreateTimerQueueTimer(&token, group, change, &token, 1, 0, 256) &&
              GetLastError() == 50 && !token,
          47);
    CHECK(CreateTimerQueueTimer(&token, group, change, &token, 1, 60000, 0), 48);
    CHECK(!WaitForSingleObject(removed, 3000) && tick == 2, 49);
    CHECK(DeleteTimerQueue(group), 50);
    output('C');
    for (U k = 0; k < 3; k++) {
        H queues[16];
        for (U i = 0; i < 16; i++) {
            queues[i] = CreateTimerQueue();
            CHECK(queues[i] && CreateTimerQueueTimer(&t, queues[i], held, &gate, 60000, 0, 0), 51);
        }
        CHECK(!CreateTimerQueue() && GetLastError() == 8, 52);
        CHECK(!CreateTimerQueueTimer(&t, 0, held, &gate, 60000, 0, 0) && GetLastError() == 8, 53);
        for (U i = 0; i < 16; i++)
            CHECK(DeleteTimerQueueEx(queues[i], JOIN), 54);
    }
    CHECK(WaitForSingleObject(reached, 0) == 258 && WaitForSingleObject(done, 0) == 258, 55);
    drop(reached);
    drop(gate);
    drop(done);
    drop(start_helper);
    drop(removed);
    output('R');
    ExitProcess(0);
}
