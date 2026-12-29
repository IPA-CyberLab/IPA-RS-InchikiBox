// Compare the time fields available to our own Win64 process with the API.
// Observe only ordering and bounds. Never publish an absolute timestamp.
#include "../msipkg/output.h"
API void GetSystemTimeAsFileTime(Q *);
API void QueryInterruptTime(Q *);
API void QueryInterruptTimePrecise(Q *);
API void Sleep(D);
static Q sample(const volatile D *words) {
    for (D i = 0; i < 64; ++i) {
        D hi = words[1], low = words[0];
        if (hi == words[2])
            return ((Q)hi << 32) | low;
    }
    ExitProcess(8);
}
void start(void) {
    const volatile D *clock = (const volatile D *)0x7ffe0008;
    const volatile D *wall = clock + 3;
    Q initial = sample(clock), first = sample(wall), before, now, after;
    Sleep(48);
    QueryInterruptTime(&before);
    now = sample(clock);
    QueryInterruptTimePrecise(&after);
    CHECK(initial < now && before <= now && now <= after, 1);
    CHECK(*(const volatile Q *)0x7ffe0008 >= now, 2);
    GetSystemTimeAsFileTime(&before);
    now = sample(wall);
    GetSystemTimeAsFileTime(&after);
    CHECK(first < now && before <= now + 500000 && now <= after + 500000, 3);
    append("elapsed=1 utc=1 split=1 wide=1");
    finish(0);
}
