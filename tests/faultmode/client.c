// Read and change only this PE's process and its calling thread. No
// failure report, upload or operating system policy change is requested.
#include "../msipkg/output.h"
API D WerGetFlags(Q, D *);
API D WerSetFlags(D);
API D GetLastError(void);
API Q GetCurrentProcess(void);
API Q GetCurrentThread(void);
API Q OpenProcess(D, int, D);
API D GetCurrentProcessId(void);
API int GetProcessPriorityBoost(Q, int *);
API int SetProcessPriorityBoost(Q, int);
API int GetThreadPriorityBoost(Q, int *);
API int SetThreadPriorityBoost(Q, int);
static void extra(Q process, Q thread) {
    D n = 0;
    int out = 0;
    Q limited = OpenProcess(0x1000, 0, GetCurrentProcessId());
    CHECK(limited && GetProcessPriorityBoost(limited, &out), 31);
    CHECK(!SetProcessPriorityBoost(limited, 1) && GetLastError() == 5, 32);
    CHECK(WerGetFlags(limited, &n) == 0x80070005 && CloseHandle(limited), 33);
    Q setter = OpenProcess(0x200, 0, GetCurrentProcessId());
    CHECK(setter && SetProcessPriorityBoost(setter, 1), 34);
    CHECK(!GetProcessPriorityBoost(setter, &out) && GetLastError() == 5, 35);
    CHECK(GetProcessPriorityBoost(process, &out) && out && CloseHandle(setter), 36);
    CHECK(!SetProcessPriorityBoost(setter, 0) && GetLastError() == 6, 37);
    CHECK(SetProcessPriorityBoost(process, 0), 38);
    Q reader = OpenProcess(0x400, 0, GetCurrentProcessId());
    CHECK(reader && !WerSetFlags(0x21) && !WerGetFlags(reader, &n) && n == 0x21, 39);
    CHECK(WerSetFlags(8) == 0x80070032 && WerSetFlags(0x80000000) == 0x80070057, 40);
    CHECK(!WerGetFlags(reader, &n) && n == 0x21 && CloseHandle(reader), 41);
    CHECK(WerGetFlags(reader, &n) == 0x80070006 && WerGetFlags(process, 0) == 0x80070057, 42);
    CHECK(!GetThreadPriorityBoost(thread, 0) && GetLastError() == 87, 43);
    CHECK(!SetThreadPriorityBoost(3, 0) && GetLastError() == 6, 44);
    CHECK(!WerSetFlags(0), 45);
}
void start(void) {
    int p = -1, t = -1, v = -1;
    Q process = GetCurrentProcess(), thread = GetCurrentThread();
    CHECK(GetProcessPriorityBoost(process, &p) && GetThreadPriorityBoost(thread, &t), 12);
    CHECK(SetProcessPriorityBoost(process, 1), 13);
    CHECK(GetProcessPriorityBoost(process, &v) && v, 14);
    CHECK(SetProcessPriorityBoost(process, 0), 15);
    CHECK(GetProcessPriorityBoost(process, &v) && !v, 16);
    CHECK(SetThreadPriorityBoost(thread, 1) && GetThreadPriorityBoost(thread, &v) && v, 17);
    CHECK(SetThreadPriorityBoost(thread, 0) && GetThreadPriorityBoost(thread, &v) && !v, 18);
    CHECK(SetProcessPriorityBoost(process, p) && SetThreadPriorityBoost(thread, t), 19);
    append("process=1 thread=1 wer=");
    D flags = 0, before = 0, status = WerGetFlags(process, &before);
    number(status);
    if (!status) {
        D first = WerSetFlags(1), second = WerGetFlags(process, &flags);
        append(" set=");
        number(first);
        append(" read=");
        number(second);
        append(" noheap=");
        number(flags & 1);
        CHECK(!WerSetFlags(before), 20);
    }
    if (private_profile())
        extra(process, thread);
    finish(0);
}
