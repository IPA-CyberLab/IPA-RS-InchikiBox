// Change only this process's own threads. Observe all seven ordinary
// levels while the child is suspended, then run it at LOWEST.
#include "../msipkg/output.h"
API Q GetCurrentThread(void);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API int GetThreadPriority(Q);
API int SetThreadPriority(Q, int);
API D ResumeThread(Q);
API int SwitchToThread(void);
API D GetLastError(void);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
static volatile D entered;
static D job(void *unused) {
    (void)unused;
    Q me = GetCurrentThread();
    entered = 1;
    if (GetThreadPriority(me) != -2)
        return 31;
    if (!SetThreadPriority(me, 1) || GetThreadPriority(me) != 1)
        return 32;
    return 73;
}
void start(void) {
    int isolated = private_profile();
    Q me = GetCurrentThread();
    int original = GetThreadPriority(me);
    CHECK(original != 0x7fffffff, 1);
    Q child = CreateThread(0, 0, job, 0, 4, 0);
    CHECK(child && !entered && !GetThreadPriority(child), 2);
    static const int levels[] = {-15, -2, -1, 0, 1, 2, 15};
    D total = 0;
    for (D i = 0; i < 7; i++) {
        CHECK(SetThreadPriority(child, levels[i]), 3);
        CHECK(GetThreadPriority(child) == levels[i], 4);
        CHECK(GetThreadPriority(me) == original && !entered, 5);
        total |= 1u << i;
    }
    CHECK(SetThreadPriority(child, -2), 6);
    if (isolated) {
        CHECK(!SetThreadPriority(child, 99) && GetLastError() == 87, 7);
        CHECK(!SetThreadPriority(me, 0x10000) && GetLastError() == 50, 8);
        CHECK(GetThreadPriority(child) == -2 && GetThreadPriority(me) == 0, 9);
    }
    CHECK(ResumeThread(child) == 1, 10);
    if (isolated) {
        CHECK(!entered, 11);
        CHECK(SwitchToThread() && entered, 12);
    }
    CHECK(WaitForSingleObject(child, 5000) == 0, 13);
    D status = 0;
    CHECK(GetExitCodeThread(child, &status) && status == 73, 14);
    CHECK(GetThreadPriority(me) == original, 15);
    CHECK(CloseHandle(child), 16);
    CHECK(GetThreadPriority(0) == 0x7fffffff && GetLastError() == 6, 17);
    CHECK(!SetThreadPriority(0, 0) && GetLastError() == 6, 18);
    append("levels=");
    number(total);
    append(" entered=");
    number(entered);
    append(" exit=");
    number(status);
    finish(0);
}
