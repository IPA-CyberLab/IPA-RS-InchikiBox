// Interpreter-only test with a finite instruction budget. Each busy
// period must eventually advance an actual CPU counter. The suspended
// and finished guest must keep exactly the same pair during those periods.
#include "../threadnames/api.h"
API int GetThreadTimes(Q, Q *, Q *, Q *, Q *);
typedef struct {
    Q kernel, user;
} Cost;
static volatile D work;
static void sample(Q h, Cost *c) {
    Q created, ended;
    CHECK(GetThreadTimes(h, &created, &ended, &c->kernel, &c->user) && created, 11);
}
static void unchanged(Q h, const Cost *old) {
    Cost now;
    sample(h, &now);
    CHECK(now.kernel == old->kernel && now.user == old->user, 12);
}
static D busy(void *ignored) {
    (void)ignored;
    Q me = GetCurrentThread();
    Cost start, now;
    sample(me, &start);
    for (unsigned n = 0; n < 128; ++n) {
        for (unsigned j = 0; j < 4096; ++j)
            work += j;
        sample(me, &now);
        CHECK(now.kernel >= start.kernel && now.user >= start.user, 13);
        if (now.kernel > start.kernel || now.user > start.user)
            return 71;
    }
    return 0;
}
void start(void) {
    (void)finish;
    (void)number;
    D code = 0;
    Q h = CreateThread(0, 0, busy, 0, 4, 0);
    CHECK(h, 14);
    Cost before, after;
    sample(h, &before);
    CHECK(busy(0) == 71, 15);
    unchanged(h, &before);
    CHECK(ResumeThread(h) == 1 && !WaitForSingleObject(h, 10000), 16);
    CHECK(GetExitCodeThread(h, &code) && code == 71, 17);
    sample(h, &after);
    CHECK(after.user > before.user || after.kernel > before.kernel, 18);
    CHECK(busy(0) == 71, 19);
    unchanged(h, &after);
    CHECK(CloseHandle(h), 20);
    ExitProcess(0);
}
