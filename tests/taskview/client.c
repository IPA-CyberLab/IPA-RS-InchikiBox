// Run only under the synthetic session broker. No host process inventory.
#include "../msipkg/output.h"
typedef struct {
    D size, used, pid;
    Q heap;
    D module, threads, parent, priority, flags;
    W name[260];
} Process;
typedef struct {
    D size, used, pid;
    Q heap;
    D module, threads, parent, priority, flags;
    char name[260];
} ProcessA;
typedef struct {
    D size, used, tid, pid, priority, delta, flags;
} Thread;
_Static_assert(sizeof(Process) == 568 && sizeof(ProcessA) == 304 && sizeof(Thread) == 28,
               "Win64 task records");
API Q CreateToolhelp32Snapshot(D, D);
API int Process32FirstW(Q, Process *);
API int Process32NextW(Q, Process *);
API int Process32First(Q, ProcessA *);
API int Process32Next(Q, ProcessA *);
API int Thread32First(Q, Thread *);
API int Thread32Next(Q, Thread *);
API D GetCurrentProcessId(void);
API D GetCurrentThreadId(void);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D ResumeThread(Q);
API D WaitForSingleObject(Q, D);
API D GetLastError(void);
API Q CreateEventW(void *, int, int, const W *);
API int SetEvent(Q);
static Process p;
static ProcessA a;
static Thread t;
static volatile D observed;
static D wake(void *arg) {
    CHECK(!arg, 10);
    observed = GetCurrentThreadId();
    return 17;
}
static void inspect(Q handle, D count, D extra, D expected) {
    p.size = sizeof(p);
    a.size = sizeof(a);
    t.size = sizeof(t);
    D own = GetCurrentProcessId(), primary = GetCurrentThreadId();
    D found = 0, list = 0, threads = 0, main_seen = 0, second_seen = 0, other = 0;
    CHECK(handle != ~(Q)0 && Process32FirstW(handle, &p), 11);
    do {
        CHECK(p.pid && p.size == sizeof(p) && p.threads == (p.pid == own ? 1 + extra : 1), 12);
        CHECK(!p.used && !p.heap && !p.module && !p.parent && p.priority == 8 && !p.flags, 13);
        CHECK(same(p.name, L"x86_64.exe") || same(p.name, L"aarch64.exe"), 14);
        if (p.pid == own)
            found++;
        else
            other = p.pid;
        list++;
    } while (Process32NextW(handle, &p));
    CHECK(GetLastError() == 18 && list == count && found == 1, 15);
    CHECK(Process32First(handle, &a) && a.size == sizeof(a), 16);
    CHECK(a.pid == own && (a.name[0] == 'a' || a.name[0] == 'x'), 17);
    CHECK(Thread32First(handle, &t), 18);
    do {
        CHECK(t.size == sizeof(t) && !t.used && !t.flags && !t.delta && t.priority == 8, 19);
        CHECK(t.pid == own || (other && t.pid == other), 20);
        if (t.pid == own) {
            if (t.tid == primary)
                main_seen++;
            else if (t.tid == expected)
                second_seen++;
            else
                ExitProcess(21);
        }
        threads++;
    } while (Thread32Next(handle, &t));
    CHECK(GetLastError() == 18 && threads == count + extra && main_seen == 1 &&
              second_seen == extra,
          22);
    if (count == 2)
        CHECK(Process32Next(handle, &a) && a.pid == other, 23);
    CHECK(!Process32Next(handle, &a) && GetLastError() == 18, 24);
}
void start(void) {
    const W *arg = GetCommandLineW();
    D len = 0;
    while (arg[len])
        len++;
    W role = len > 1 ? arg[len - 1] : 0;
    D count = role == '1' || role == '2' ? 2 : 1;
    Q ready = CreateEventW(0, 0, 0, L"TasksReady"), done = CreateEventW(0, 0, 0, L"TasksDone");
    CHECK(ready && done, 25);
    if (role == '2') {
        CHECK(SetEvent(ready) && WaitForSingleObject(done, 5000) == 0, 26);
        ExitProcess(0);
    }
    if (count == 2)
        CHECK(WaitForSingleObject(ready, 5000) == 0, 27);
    Q before = CreateToolhelp32Snapshot(6, 0xffffffff);
    D tid = 0;
    Q new_thread = CreateThread(0, 0, wake, 0, 4, &tid);
    CHECK(new_thread && tid && !observed, 28);
    Q during = CreateToolhelp32Snapshot(6, 0);
    CHECK(ResumeThread(new_thread) == 1 && WaitForSingleObject(new_thread, 5000) == 0 &&
              observed == tid,
          29);
    Q after = CreateToolhelp32Snapshot(6, 0);
    inspect(during, count, 1, tid);
    inspect(before, count, 0, 0);
    inspect(after, count, 0, 0);
    CHECK(CloseHandle(before) && CloseHandle(during) && CloseHandle(after) &&
              CloseHandle(new_thread),
          30);
    Q only = CreateToolhelp32Snapshot(2, 0);
    CHECK(only != ~(Q)0 && !Thread32First(only, &t) && GetLastError() == 18, 31);
    CHECK(!Process32FirstW(after, &p) && GetLastError() == 6, 32);
    p.size = 4;
    CHECK(!Process32FirstW(only, &p) && GetLastError() == 24 && p.size == 4, 33);
    CHECK(CloseHandle(only), 34);
    CHECK(CreateToolhelp32Snapshot(8, 0) == ~(Q)0 && GetLastError() == 50, 35);
    CHECK(SetEvent(done) && CloseHandle(ready) && CloseHandle(done), 36);
    append("processes=");
    number(count);
    append(" suspended=");
    number(count + 1);
    append(" retired=");
    number(count);
    finish(0);
}
