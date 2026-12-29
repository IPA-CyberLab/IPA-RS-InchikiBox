// Compare only stack sizes, region states and suspended startup order.
#include "../msipkg/output.h"
typedef struct {
    D length;
    void *security;
    int inherit;
} Attributes;
typedef struct {
    Q base, allocation;
    D initial, partition;
    Q bytes;
    D state, protect, type, padding;
} Region;
typedef struct {
    Q wanted, top, first, deepest;
    volatile D entered;
    D commit, before, after, lower;
} Job;
API Q CreateThread(Attributes *, Q, D (*)(void *), void *, D, D *);
API D GetLastError(void);
API void GetCurrentThreadStackLimits(Q *, Q *);
API Q VirtualQuery(const void *, Region *, Q);
API D ResumeThread(Q);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
static __declspec(noinline) D depth(Job *job, unsigned level) {
    volatile B buffer[1024];
    buffer[0] = (B)level;
    buffer[1023] = (B)(level + 1);
    if (level) {
        D child = depth(job, level - 1);
        CHECK(buffer[0] == level && buffer[1023] == level + 1, 15);
        return child + buffer[0];
    }
    job->deepest = (Q)&buffer[0];
    return buffer[0];
}
static D worker(void *arg) {
    Job *job = arg;
    job->entered++;
    Q bottom;
    GetCurrentThreadStackLimits(&bottom, &job->top);
    Region info;
    job->first = (Q)&info;
    CHECK(VirtualQuery(&info, &info, sizeof info) == sizeof info && info.state == 0x1000 &&
              info.type == 0x20000 && info.protect == 4 && bottom <= job->first &&
              job->first < job->top && job->top - info.allocation >= job->wanted,
          10);
    Q base = info.allocation;
    job->lower = bottom == base;
    Q test = job->top - 98304;
    CHECK(VirtualQuery((void *)test, &info, sizeof info) == sizeof info && info.allocation == base,
          11);
    job->before = info.state == 0x1000 && info.protect == 4;
    CHECK(!job->commit || job->before, 12);
    CHECK(depth(job, 128) == 128 * 129 / 2 && job->first - job->deepest >= 128 * 1024, 13);
    CHECK(VirtualQuery((void *)test, &info, sizeof info) == sizeof info &&
              info.allocation == base && info.state == 0x1000 && info.protect == 4,
          14);
    job->after = 1;
    return 57;
}
static void check(int commit) {
    Attributes sa = {sizeof sa, 0, 0};
    Job job = {.wanted = commit ? 196609 : 2097152, .commit = commit};
    D id = 0, result = 0;
    Q thread = CreateThread(commit ? &sa : 0, job.wanted, worker, &job, commit ? 4 : 0x10004, &id);
    CHECK(thread && id && !job.entered, 20 + commit);
    CHECK(ResumeThread(thread) == 1 && WaitForSingleObject(thread, 5000) == 0, 22);
    CHECK(GetExitCodeThread(thread, &result) && result == 57 && job.entered == 1 &&
              CloseHandle(thread),
          23);
    append(commit ? " commit=" : "reserve=");
    number(job.lower);
    number(job.before);
    number(job.after);
    if (private_profile()) {
        Region info;
        CHECK(VirtualQuery((void *)job.first, &info, sizeof info) == sizeof info &&
                  !info.allocation && info.state == 0x10000,
              24);
    }
}
void start(void) {
    if (private_profile()) {
        D id = 117;
        Attributes bad = {sizeof bad, 0, 1};
        CHECK(!CreateThread(&bad, 0, worker, 0, 4, &id) && GetLastError() == 50 && id == 117, 30);
        CHECK(!CreateThread(0, 0, worker, 0, 2, &id) && GetLastError() == 50 && id == 117, 31);
        CHECK(!CreateThread(0, ~0ull, worker, 0, 0x10004, &id) && GetLastError() == 8 && id == 117,
              32);
    }
    check(0);
    check(1);
    finish(0);
}
