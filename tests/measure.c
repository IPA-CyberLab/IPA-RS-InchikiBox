// Measure the whole CLI lifetime from a small, separate Linux process.
#include "../src/linux.h"
static u64 now(void) {
    long ts[2];
    if (call(Clock, 1, ts, 0))
        quit(254);
    return ts[0] * 1000000000ul + ts[1];
}
static void label(const char *s) {
    unsigned n = 0;
    while (s[n])
        ++n;
    call(Write, 2, s, n);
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
    long child;
    do {
        child = sys(Wait4, pid, (long)&status, 0, (long)usage, 0);
    } while (child == -4);
    if (child != pid)
        quit(254);
    u64 elapsed = now() - start;
    // Keep failed samples out of numeric data. In particular the wrapper's
    // 254 must be distinguishable from a regular process exit with that code.
    int signal = status & 127;
    if (signal) {
        label("measure: signal=");
        number(signal, ' ');
        label("elapsed-ns=");
    }
    number(elapsed, ' ');
    if (signal)
        label("maxrss-kib=");
    number(usage[4], ' ');
    if (signal)
        label("cpu-us=");
    number(usage[0] * 1000000 + usage[1] + usage[2] * 1000000 + usage[3], '\n');
    quit(signal ? 254 : status >> 8);
}
