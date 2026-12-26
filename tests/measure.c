// Measure the whole CLI lifetime from a small, separate Linux process.
#include "../src/linux.h"
static u64 now(void) {
    long ts[2];
    if (call(Clock, 1, ts, 0))
        quit(254);
    return ts[0] * 1000000000ul + ts[1];
}
static void number(u64 x, char end) {
    char buf[32];
    unsigned i = 31;
    buf[i] = end;
    do {
        buf[--i] = '0' + x % 10;
        x /= 10;
    } while (x);
    call(Write, 2, buf + i, 32 - i);
}
void boot(long *args) {
    if (args[0] < 3)
        quit(254);
    u64 start = now();
    long pid = call(Clone, 17, 0, 0);
    if (pid < 0)
        quit(254);
    if (!pid) {
#if defined(__x86_64__)
        call(59, args[2], args + 2, args + args[0] + 2);
#else
        call(221, args[2], args + 2, args + args[0] + 2);
#endif
        quit(254);
    }
    int status;
    long usage[18];
    if (sys(Wait4, pid, (long)&status, 0, (long)usage, 0) != pid || (status & 127))
        quit(254);
    number(now() - start, ' ');
    number(usage[4], ' ');
    number(usage[0] * 1000000 + usage[1] + usage[2] * 1000000 + usage[3], '\n');
    quit(status >> 8);
}
