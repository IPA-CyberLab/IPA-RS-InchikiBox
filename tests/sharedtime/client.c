// Compare the time fields available to our own Win64 process with the API.
// Observe only ordering and bounds. Never publish an absolute timestamp.
#include "../msipkg/output.h"
API void GetSystemTimeAsFileTime(Q *);
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
typedef void (*InterruptClock)(Q *);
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
    Q kernel = GetModuleHandleW(L"kernel32.dll"), base = GetModuleHandleW(L"kernelbase.dll");
    CHECK(kernel && base, 4);
    Q a = GetProcAddress(kernel, "QueryInterruptTime");
    Q b = GetProcAddress(kernel, "QueryInterruptTimePrecise");
    Q c = GetProcAddress(base, "QueryInterruptTime");
    Q d = GetProcAddress(base, "QueryInterruptTimePrecise");
    InterruptClock regular = (InterruptClock)(a ? a : c);
    InterruptClock precise = (InterruptClock)(b ? b : d);
    CHECK(regular && precise, 5);
    Sleep(48);
    regular(&before);
    now = sample(clock);
    precise(&after);
    CHECK(initial < now && before <= now && now <= after, 1);
    CHECK(*(const volatile Q *)0x7ffe0008 >= now, 2);
    GetSystemTimeAsFileTime(&before);
    now = sample(wall);
    GetSystemTimeAsFileTime(&after);
    CHECK(first < now && before <= now + 500000 && now <= after + 500000, 3);
    append("elapsed=1 utc=1 split=1 wide=1");
    append(" exports=");
    number(!!a);
    number(!!b);
    number(!!c);
    number(!!d);
    finish(0);
}
