// Use an atomic signal-and-wait handoff, not a sleep or polling delay.
#include "../logwrite/log.h"
API int PulseEvent(H);
API H OpenEventW(D, int, const W *);
API H CreateThread(H, unsigned long long, D (*)(H), H, D, D *);
API D SignalObjectAndWait(H, H, D, int);
API D WaitForMultipleObjects(D, const H *, int, D);
static H ready, done;
static D wait_for_pulse(H gate) {
    CHECK(SignalObjectAndWait(ready, gate, 6000, 0) == 0, 1);
    signal(done);
    return 0;
}
static void run(int manual) {
    H gate = CreateEventW(0, manual, 1, L"合図");
    CHECK(gate && PulseEvent(gate) && WaitForSingleObject(gate, 0) == 258, 2);
    H query = OpenEventW(0x100000, 0, L"合図");
    CHECK(query && !PulseEvent(query) && GetLastError() == 5, 3);
    H threads[2];
    for (D i = 0; i < 2; i++) {
        threads[i] = CreateThread(0, 0, wait_for_pulse, gate, 0, 0);
        CHECK(threads[i], 4);
        await(ready);
    }
    CHECK(PulseEvent(gate), 5);
    await(done);
    if (!manual) {
        CHECK(WaitForMultipleObjects(2, threads, 1, 0) == 258, 6);
        CHECK(PulseEvent(gate), 7);
        await(done);
    }
    CHECK(!WaitForMultipleObjects(2, threads, 1, 6000), 8);
    CHECK(WaitForSingleObject(gate, 0) == 258, 9);
    CHECK(!PulseEvent(threads[0]) && GetLastError() == 6, 10);
    CHECK(CloseHandle(threads[0]) && CloseHandle(threads[1]), 11);
    CHECK(CloseHandle(query) && CloseHandle(gate), 12);
    CHECK(!PulseEvent(gate) && GetLastError() == 6, 13);
}
void start(void) {
    ready = rendezvous(0);
    done = rendezvous(0);
    run(0);
    run(1);
    finish(ready, done);
}
