// Host verification only. Name the stream and member explicitly. Neither
// can affect a pathname. All compound file reads use the already pinned,
// per-chunk authenticated reader, including the second pass to the pipe.
#include "cfb.h"
#include "cfbcursor.h"
#include "cfbsweep.h"
#include "msistreamname.h"
static CfbCursor container;
static CfbSweep scan;
static CfbChain data_chain;
static const u8 *stream_key, *member_key;
static u32 archive_fetch(void *context, u32 offset, u8 *out, u32 n) {
    return read_archive(context, offset, out, n) ? 0 : size;
}
static u32 archive_stream(void *context, unsigned offset, u8 *out, unsigned n) {
    return cf_sweep_read(context, offset, out, n) ? CabOk : CabIo;
}
static unsigned embedded_member(void) {
    u16 key[62], encoded[31];
    unsigned n = 0;
    while (stream_key[n]) {
        if (n >= 62 || msi_alphabet(stream_key[n]) < 0)
            quit(2);
        key[n] = stream_key[n];
        n++;
    }
    n = msi_encoded((MsiText){key, n}, encoded, 0);
    if (!n || !member_key[0])
        quit(2);
    for (unsigned i = 0; member_key[i]; i++)
        if (i >= CabName || !cab_identifier(member_key[i], i == 0))
            quit(2);
    u8 root[128], entry[128];
    if (!cf_open(&container, archive_fetch, 0, root) || decode(root + 80, 8) != 0xc1084 ||
        decode(root + 88, 8) != 0x46000000000000c0ull ||
        !cf_entry(&container, encoded, n, entry) || decode(entry + 64, 2) != 2 * (n + 1))
        quit(5);
    for (unsigned i = 0; i < n; i++)
        if (decode(entry + 2 * i, 2) != encoded[i])
            quit(5);
    u64 total = decode(entry + 120, 8);
    if (total < 44 || total > size || total > CabLimit)
        quit(5);
    u32 status;
    if (total < 4096) {
        static u8 mini[4096];
        unsigned used;
        if (!cf_read(&container, encoded, n, mini, total, &used) || used != total)
            quit(5);
        status = cab_open(&cabinet, cab_memory, mini, used);
    } else {
        data_chain = (CfbChain){.next = decode(entry + 116, 4),
                                .length = (total + container.sector - 1) / container.sector};
        if (!cf_sweep_begin(&scan, &container, &data_chain, total, archive_fetch, 0))
            quit(5);
        status = cab_open(&cabinet, archive_stream, &scan, total);
    }
    if (status)
        quit(status);
    for (unsigned i = 0; i < cabinet.count; i++)
        if (cab_same(cabinet.head + cabinet.members[i].key, member_key))
            return i + 1;
    quit(5);
}
