// Independent host comparator input. This program has no PE execution
// engine. It can only read fd 0 with pread and write to a pipe on fd 1.
// Both pins are supplied by the operator. No bytes leave the process
// before both checks have completed on the private snapshot.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/encoding.h"
#include "../src/harden.h"
#include "../src/sha256.h"
#include "../src/cfb.h"
#include "../src/cfbcursor.h"
#include "../src/cfbsweep.h"
#include "../src/msistreamname.h"
enum {
    AtRead = Audit == 0xc000003e ? 17 : 67,
    GetOwner = Audit == 0xc000003e ? 107 : 175,
    FileControl = Audit == 0xc000003e ? 72 : 25,
    Lock = Audit == 0xc000003e ? 73 : 32
};
static CfbCursor cursor;
static CfbChain chain;
static CfbSweep scan;
static u8 object[4u << 20];
static u32 size;
static int protect(void) {
    struct rule {
        u16 code;
        u8 yes, no;
        u32 k;
    } rules[] = {
        {32, 0, 0, 4}, {21, 1, 0, Audit}, {6, 0, 0, 0},
        {32, 0, 0, 0}, {21, 7, 0, Exit},
        {21, 0, 2, AtRead}, {32, 0, 0, 16}, {21, 4, 3, 0},
        {21, 0, 2, Write}, {32, 0, 0, 16}, {21, 1, 0, 1},
        {6, 0, 0, 0x50001}, {6, 0, 0, 0x7fff0000}
    };
    struct {
        u16 count;
        struct rule *code;
    } program = {sizeof rules / sizeof *rules, rules};
    if (call(Prctl, 22, 2, &program))
        return 0;
    return call(AtRead, 1, 0, 0) == -1 && call(Write, 2, 0, 0) == -1 &&
           call(Read, 0, 0, 0) == -1 && call(Write, 0, 0, 0) == -1 &&
           call(Socket, 2, 1, 0) == -1 && call(OpenAt, -100, "/", 0) == -1 &&
           call(Clone, -1, 0, 0) == -1 && sys(Map, 0, 4096, 3, 0x22, -1) == -1;
}
static int descriptors(void) {
    u8 st[256];
    unsigned mode = Audit == 0xc000003e ? 24 : 16;
    long flags = call(FileControl, 0, 3, 0);
    if (flags < 0 || (flags & 3) || call(StatFd, 1, st, 0) ||
        (decode(st + mode, 4) & 0170000) != 0010000 || call(StatFd, 0, st, 0) ||
        decode(st + mode, 4) != 0100400 ||
        decode(st + (mode == 24 ? 16 : 20), mode == 24 ? 8 : 4) != 1 ||
        decode(st + (mode == 24 ? 28 : 24), 4) != (u64)call(GetOwner, 0, 0, 0) ||
        call(Lock, 0, 1 | 4, 0) || call(StatFd, 0, st, 0))
        return 0;
    u64 total = decode(st + 48, 8);
    if (total < 1536 || total > CfMax || total % 512)
        return 0;
    size = total;
    return 1;
}
static u32 fetch(void *context, u32 offset, u8 *to, u32 n) {
    (void)context;
    if (offset > size || n > size - offset)
        return 0;
    while (n) {
        long got = sys(AtRead, 0, (long)to, n, offset, 0);
        if (got == -4)
            continue;
        if (got <= 0 || (u64)got > n)
            return 0;
        n -= got;
        offset += got;
        to += got;
    }
    return size;
}
static int agrees(Sha256 *context, const char *hex) {
    static const char digits[] = "0123456789abcdef";
    u8 hash[32];
    sha256_end(context, hash);
    for (unsigned i = 0; i < 32; i++)
        if (hex[2 * i] != digits[hash[i] >> 4] || hex[2 * i + 1] != digits[hash[i] & 15])
            return 0;
    return !hex[64];
}
static int container_digest(const char *hex) {
    Sha256 context;
    sha256_begin(&context);
    for (unsigned pos = 0; pos < size;) {
        u32 n = size - pos > CfWindow ? CfWindow : size - pos;
        if (!fetch(0, pos, scan.data, n))
            return 0;
        sha256_feed(&context, scan.data, n);
        pos += n;
    }
    return agrees(&context, hex);
}
static unsigned label(const char *key, u16 *encoded) {
    u16 full[62] = {'B', 'i', 'n', 'a', 'r', 'y', '.'};
    unsigned n = 0;
    for (; key[n]; n++) {
        u8 ch = key[n];
        if (n >= 55 || !((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                         ch == '_' || (n && (ch == '.' || (ch >= '0' && ch <= '9')))))
            return 0;
        full[n + 7] = ch;
    }
    return n ? msi_encoded((MsiText){full, n + 7}, encoded, 0) : 0;
}
static int snapshot(const u16 *encoded, unsigned units, unsigned n) {
    u8 root[128], entry[128];
    if (!cf_open(&cursor, fetch, 0, root) || decode(root + 80, 8) != 0xc1084 ||
        decode(root + 88, 8) != 0x46000000000000c0ull ||
        !cf_entry(&cursor, encoded, units, entry) || decode(entry + 120, 8) != n ||
        decode(entry + 64, 2) != (units + 1) * 2)
        return 0;
    for (unsigned i = 0; i < units; i++)
        if (decode(entry + 2 * i, 2) != encoded[i])
            return 0;
    if (n < 4096) {
        unsigned written;
        return cf_read(&cursor, encoded, units, object, n, &written) && written == n;
    }
    chain.next = decode(entry + 116, 4);
    chain.length = (n + cursor.sector - 1) / cursor.sector;
    if (!cf_sweep_begin(&scan, &cursor, &chain, n, fetch, 0))
        return 0;
    for (unsigned pos = 0; pos < n;) {
        unsigned part = n - pos > 4096 ? 4096 : n - pos;
        if (!cf_sweep_read(&scan, pos, object + pos, part))
            return 0;
        pos += part;
    }
    return 1;
}
void boot(u64 *args) {
    if (!prepare_process() || !close_extra_files() || !cap_resource(0, 8) ||
        !cap_resource(9, 32ul << 20) || !descriptors() || !protect())
        quit(3);
    discard_host_environment(args);
    if (args[0] != 5)
        quit(2);
    u16 encoded[31];
    unsigned units = label((const char *)args[2], encoded);
    const char *p = (const char *)args[3];
    if (!units || *p < '1' || *p > '9')
        quit(2);
    unsigned n = 0;
    while (*p) {
        if (*p < '0' || *p > '9')
            quit(2);
        n = n * 10 + *p++ - '0';
        if (n > sizeof object)
            quit(2);
    }
    if (!container_digest((const char *)args[4]))
        quit(4);
    if (!snapshot(encoded, units, n))
        quit(5);
    Sha256 record;
    sha256_begin(&record);
    sha256_feed(&record, object, n);
    if (!agrees(&record, (const char *)args[5]))
        quit(6);
    unsigned sent = 0;
    while (sent < n) {
        long done = call(Write, 1, object + sent, n - sent);
        if (done == -4)
            continue;
        if (done <= 0 || (u64)done > n - sent)
            quit(7);
        sent += done;
    }
    quit(0);
}
