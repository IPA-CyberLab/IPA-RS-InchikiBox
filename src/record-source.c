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
#include "readonly-input.h"
static CfbCursor cursor;
static CfbChain chain;
static CfbSweep scan;
static u8 object[4u << 20];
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
        !cap_resource(9, 32ul << 20) || !descriptors(1536, CfMax, 512) || !protect())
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
