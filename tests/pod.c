// Dedicated, host-native test driver for a single (host, PE) Kubernetes cell.
// The runtime is exec'd with just its ordinary positional PE argument.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "fixture-hash.h"
#if defined(__x86_64__)
#define HOST "x86_64"
enum { Dup3 = 292, Uname = 63, Random = 318, Exec = 59, Machine = 62 };
#else
#define HOST "aarch64"
enum { Dup3 = 24, Uname = 160, Random = 278, Exec = 221, Machine = 183 };
#endif
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
static const char *const settings[] = {"-O0.exe\t", "-Oz.exe\t", "-O2.exe\t", "-O3.exe\t"};
_Static_assert(COUNT(hashes) == 2 * COUNT(settings), "fixture matrix");
static const char digits[] = "0123456789abcdef";
static unsigned length(const char *p) {
    unsigned n = 0;
    while (p[n])
        n++;
    return n;
}
static int same(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static _Noreturn void error(const char *why) {
    call(Write, 2, why, length(why));
    call(Write, 2, "\n", 1);
    quit(1);
}
static void put(int fd, const void *p, unsigned size) {
    if (call(Write, fd, p, size) != size)
        error("write failed");
}
static u64 now(void) {
    long ts[2];
    if (call(Clock, 1, ts, 0))
        error("clock failed");
    return ts[0] * 1000000000ul + ts[1];
}
static char *append(char *p, const char *s) {
    while (*s)
        *p++ = *s++;
    return p;
}
static char *decimal(char *p, u64 n) {
    if (n >= 10)
        p = decimal(p, n / 10);
    *p++ = '0' + n % 10;
    return p;
}
// Reads at most cap bytes, including on a short pipe read.
static unsigned read_up_to(int fd, void *p, unsigned cap) {
    unsigned off = 0;
    while (off < cap) {
        long n = call(Read, fd, (u8 *)p + off, cap - off);
        if (n == -4)
            continue;
        if (n < 0)
            error("read failed");
        if (!n)
            break;
        off += n;
    }
    return off;
}
static int open_regular(const char *path) {
    int fd = call(OpenAt, -100, path, 0x800);
    u8 info[256];
    if (fd < 3 || call(StatFd, fd, info, 0) || (info[Machine == 62 ? 25 : 17] & 0xf0) != 0x80)
        error("regular input file required");
    return fd;
}
// Print a bounded CPU identifier when the host exposes one. The operator
// independently verifies node identity and physical CPU inventory.
static void metadata(void) {
    int fd = call(OpenAt, -100, "/proc/cpuinfo", 0);
    if (fd < 3)
        error("cpuinfo unavailable");
    char cpu[4097];
    unsigned n = read_up_to(fd, cpu, sizeof(cpu) - 1);
    call(Close, fd, 0, 0);
    cpu[n] = 0;
    const char *keys[] = {"model name", "CPU implementer", "CPU part", "CPU revision"};
    for (char *p = cpu; *p;) {
        char *e = p;
        while (*e && *e != '\n')
            e++;
        if (!*e || e == p)
            break;
        *e = 0;
        for (unsigned i = 0; i < COUNT(keys); i++) {
            unsigned j = 0;
            while (keys[i][j] && p[j] == keys[i][j])
                j++;
            if (!keys[i][j] && e - p < 200) {
                char line[220];
                char *q = append(append(line, "# "), p);
                *q++ = '\n';
                put(1, line, q - line);
            }
        }
        p = e + 1;
    }
}
static unsigned nybble(char x) {
    return x <= '9' ? x - '0' : x - 'a' + 10;
}
// Each random size occurs only once per PE. Exclude the common vectors
// of that size as well, including the fixed one-byte NUL.
static int common_input(const u8 *buf, unsigned n) {
    for (unsigned j = 0; j < COUNT(vectors); j++) {
        const char *v = vectors[j];
        if (length(v) != 2 * n)
            continue;
        unsigned i = 0;
        while (i < n && v[2 * i] == digits[buf[i] >> 4] && v[2 * i + 1] == digits[buf[i] & 15])
            i++;
        if (i == n)
            return 1;
    }
    return 0;
}
static unsigned trial_data(unsigned trial, u8 *buf) {
    static const u8 sizes[] = {1, 7, 15, 16, 17, 33, 65, 127, 128};
    if (trial < COUNT(vectors)) {
        const char *s = vectors[trial];
        unsigned n = length(s) / 2;
        for (unsigned i = 0; i < n; i++)
            buf[i] = nybble(s[i * 2]) * 16 + nybble(s[i * 2 + 1]);
        return n;
    }
    trial -= COUNT(vectors);
    if (trial >= COUNT(sizes))
        return 0;
    unsigned n = sizes[trial];
    do {
        if (call(Random, buf, n, 0) != n)
            error("getrandom failed");
    } while (buf[n - 1] == 10 || common_input(buf, n));
    return n;
}
static void trial(const char *runtime, const char *path, const char *guest, unsigned opt,
                  const char *digest, const u8 *buf, unsigned n) {
    int in[2], out[2], status;
    if (call(Pipe2, in, 0, 0) || call(Pipe2, out, 0, 0) || in[0] < 3)
        error("pipes failed");
    // The complete bounded payload fits even in a single-page pipe.
    put(in[1], buf, n);
    call(Close, in[1], 0, 0);
    u64 start = now();
    long pid = call(Clone, 17, 0, 0);
    if (pid < 0)
        error("clone failed");
    if (!pid) {
        if (call(Dup3, in[0], 0, 0) != 0 || call(Dup3, out[1], 1, 0) != 1)
            error("dup3 failed");
        call(Close, in[0], 0, 0);
        call(Close, out[0], 0, 0);
        call(Close, out[1], 0, 0);
        const char *args[] = {runtime, path, 0};
        call(Exec, runtime, args, args + 2);
        error("exec failed");
    }
    call(Close, in[0], 0, 0);
    call(Close, out[1], 0, 0);
    char actual[8], expect[8];
    unsigned got = read_up_to(out[0], actual, sizeof(actual));
    call(Close, out[0], 0, 0);
    long usage[18];
    if (sys(Wait4, pid, (long)&status, 0, (long)usage, 0) != pid || (status & 127))
        error("runtime terminated abnormally");
    u64 elapsed = now() - start;
    unsigned sum = 0;
    for (unsigned i = 0; i < n; i++)
        sum += buf[i];
    if (decimal(expect, sum) - expect != got)
        error("unexpected stdout length");
    for (unsigned i = 0; i < got; i++)
        if (actual[i] != expect[i])
            error("unexpected stdout");
    if ((unsigned)(status >> 8) != sum % 251)
        error("unexpected exit code");
    char row[640];
    char *p = append(row, RECORD_COMMIT "\t" HOST "\t");
    p = append(append(p, guest), "\tinterpreter\ttests/pe/");
    p = append(append(p, guest), settings[opt]);
    p = append(p, digest);
    *p++ = '\t';
    for (unsigned i = 0; i < n; i++) {
        *p++ = digits[buf[i] >> 4];
        *p++ = digits[buf[i] & 15];
    }
    *p++ = '\t';
    for (unsigned i = 0; i < got; i++)
        *p++ = actual[i];
    *p++ = '\t';
    p = decimal(p, status >> 8);
    *p++ = '\t';
    p = decimal(p, elapsed);
    *p++ = '\t';
    if (usage[4])
        p = decimal(p, usage[4]);
    *p++ = '\t';
    p = decimal(p, (usage[0] + usage[2]) * 1000000ul + usage[1] + usage[3]);
    *p++ = '\n';
    put(1, row, p - row);
}
void boot(long *stack) {
    if (stack[0] != 4 + COUNT(settings))
        error("usage: probe HOST GUEST RUNTIME O0.exe Oz.exe O2.exe O3.exe");
    const char **argv = (const char **)(stack + 1);
    char uname[6][65];
    if (call(Uname, uname, 0, 0) || !same(uname[4], HOST) || !same(argv[1], HOST))
        error("host mismatch");
    unsigned column = same(argv[2], "aarch64") ? COUNT(settings) : 0;
    if (!column && !same(argv[2], "x86_64"))
        error("invalid PE column");
    int fd = open_regular(argv[3]);
    u8 hdr[20];
    if (read_up_to(fd, hdr, 20) != 20 || hdr[0] != 127 || hdr[1] != 'E' || hdr[2] != 'L' ||
        hdr[3] != 'F' || hdr[4] != 2 || hdr[5] != 1 || hdr[18] != Machine || hdr[19])
        error("host ELF mismatch");
    call(Close, fd, 0, 0);
    char path[COUNT(settings)][32], digests[COUNT(settings)][65];
    for (unsigned opt = 0; opt < COUNT(settings); opt++) {
        int pe = open_regular(argv[4 + opt]);
        u8 data[4096 + 128];
        unsigned n = read_up_to(pe, data, 4097);
        if (!n || n > 4096)
            error("unexpected fixture size");
        checksum(data, n, digests[opt]);
        if (!same(digests[opt], hashes[column + opt]))
            error("fixture SHA-256 mismatch");
        // Keep the verified descriptor open. The runtime reads at offset zero.
        *decimal(append(path[opt], "/proc/self/fd/"), pe) = 0;
    }
    metadata();
    const char header[] = "commit\thost\tguest\tmethod\tfile\tsha256\tinput_"
                          "hex\tstdout\trc\telapsed_ns\tmaxrss_kib\tcpu_us\n";
    put(1, header, sizeof(header) - 1);
    for (unsigned opt = 0; opt < COUNT(settings); opt++) {
        u8 bytes[128];
        for (unsigned i = 0, n; (n = trial_data(i, bytes)); i++)
            trial(argv[3], path[opt], argv[2], opt, digests[opt], bytes, n);
    }
    quit(0);
}
