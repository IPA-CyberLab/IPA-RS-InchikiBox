// A long sequence of nonblocking scheduler passes must leave real
// event waits intact. No wall-clock based thread ordering assumptions.
#include "../msipkg/output.h"
API Q CreateEventW(void *, int, int, const W *);
API int SetEvent(Q);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API int SwitchToThread(void);
API D WaitForSingleObject(Q, D);
API D WaitForMultipleObjects(D, const Q *, int, D);
API int GetExitCodeThread(Q, D *);
static Q gate;
static D worker(void *p) {
    return WaitForSingleObject(gate, 0xffffffff) == 0 ? 41 + (D)(Q)p : 17;
}
void start(void) {
    gate = CreateEventW(0, 1, 0, 0);
    CHECK(gate, 1);
    Q threads[5];
    for (D i = 0; i < 5; ++i) {
        threads[i] = CreateThread(0, 0, worker, (void *)(Q)i, 0, 0);
        CHECK(threads[i], 2);
    }
    for (D i = 0; i < 1500; ++i)
        SwitchToThread();
    CHECK(WaitForMultipleObjects(5, threads, 0, 0) == 258, 3);
    CHECK(SetEvent(gate), 4);
    CHECK(WaitForMultipleObjects(5, threads, 1, 5000) == 0, 5);
    D total = 0;
    for (D i = 0; i < 5; ++i) {
        D status;
        CHECK(GetExitCodeThread(threads[i], &status) && status == 41 + i, 6);
        total += status;
        CHECK(CloseHandle(threads[i]), 7);
    }
    CHECK(CloseHandle(gate), 8);
    append("waiting=5 yields=1500 total=");
    number(total);
    finish(0);
}
