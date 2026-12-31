// Compare relationships between FILETIMEs. Actual timestamps, scheduler
// granularity and the exit field of a running thread are not portable.
#include "../threadnames/api.h"
API Q OpenThread(D, int, D);
API int GetThreadTimes(Q, Q *, Q *, Q *, Q *);
typedef struct {
    Q created, ended, kernel, user;
} Times;
static void field(D value) {
    if (pos)
        append(",");
    number(value);
}
static void sample(Q h, Times *t) {
    SetLastError(0x7351);
    int ok = GetThreadTimes(h, &t->created, &t->ended, &t->kernel, &t->user);
    D err = GetLastError();
    field(!!ok);
    field(err);
    CHECK(ok && t->created, 11);
}
static void rejected(Q h) {
    Times t = {11, 22, 33, 44};
    SetLastError(0x7351);
    int ok = GetThreadTimes(h, &t.created, &t.ended, &t.kernel, &t.user);
    D err = GetLastError();
    field(!!ok);
    field(err);
    field(t.created == 11 && t.ended == 22 && t.kernel == 33 && t.user == 44);
}
static Times first, last;
static volatile D progress;
static D worker(void *ignored) {
    (void)ignored;
    sample(GetCurrentThread(), &first);
    for (D i = 0; i < 40001; ++i)
        progress += i;
    sample(GetCurrentThread(), &last);
    return 47;
}
static void ordered(const Times *a, const Times *b) {
    field(a->created == b->created);
    field(a->kernel <= b->kernel);
    field(a->user <= b->user);
}
void start(void) {
    Times parent, suspended, alias, done, final, again;
    sample(GetCurrentThread(), &parent);
    rejected(0);
    D id = 0;
    Q h = CreateThread(0, 0, worker, 0, 4, &id);
    CHECK(h && id, 12);
    Q limited = OpenThread(0x800, 0, id), waits = OpenThread(0x100000, 0, id);
    CHECK(limited && waits, 13);
    sample(h, &suspended);
    sample(limited, &alias);
    ordered(&suspended, &alias);
    field(suspended.created >= parent.created);
    rejected(waits);
    CHECK(ResumeThread(h) == 1 && !WaitForSingleObject(waits, 10000), 14);
    D code = 0;
    CHECK(GetExitCodeThread(h, &code) && code == 47 && progress == 800020000, 15);
    sample(h, &done);
    CHECK(CloseHandle(h), 16);
    sample(limited, &final);
    ordered(&suspended, &first);
    ordered(&first, &last);
    ordered(&last, &done);
    ordered(&done, &final);
    field(done.ended >= done.created);
    field(done.ended == final.ended);
    field(done.kernel == final.kernel && done.user == final.user);
    CHECK(CloseHandle(limited), 17);
    rejected(limited);
    CHECK(CloseHandle(waits), 18);
    sample(GetCurrentThread(), &again);
    ordered(&parent, &again);
    finish(0);
}
