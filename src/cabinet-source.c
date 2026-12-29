// Offline comparison input only. File names in the cabinet never become
// paths. Verify the operator's archive pin, every block and the requested
// member before optionally copying it to a pipe. No PE execution engine.
#include "linux.h"
#include "bytes.h"
#include "encoding.h"
#include "harden.h"
#include "sha256.h"
#include "readonly-input.h"
#include "cabinet.h"
#include "lzx.h"

enum { ArchiveLimit = 512u << 20, Chunk = 1u << 17 };
static u8 hashes[ArchiveLimit / Chunk][32], cache[Chunk], packet[65535];
static unsigned cached, start;
static Cabinet cabinet;
static Lzx lzx;

static unsigned number(const char *s) {
    if (!*s)
        quit(2);
    u64 n = 0;
    do {
        if (*s < '0' || *s > '9')
            quit(2);
        n = 10 * n + *s++ - '0';
        if (n > ArchiveLimit)
            quit(2);
    } while (*s);
    return n;
}
static unsigned page_bytes(unsigned at) {
    return size - at < Chunk ? size - at : Chunk;
}
static void block_digest(unsigned n, u8 *out) {
    Sha256 sha;
    sha256_begin(&sha);
    sha256_feed(&sha, cache, n);
    sha256_end(&sha, out);
}
static int index_archive(const char *hex) {
    Sha256 sha;
    sha256_begin(&sha);
    for (unsigned at = 0; at < size; at += Chunk) {
        unsigned n = page_bytes(at);
        if (!fetch(0, at, cache, n))
            return 0;
        sha256_feed(&sha, cache, n);
        block_digest(n, hashes[at / Chunk]);
    }
    return agrees(&sha, hex);
}
// The advisory lock alone is insufficient. Check each input extent
// against the same private snapshot of hashes on every read pass.
static u32 read_archive(void *context, unsigned offset, u8 *to, unsigned n) {
    (void)context;
    if (offset > size - start || n > size - start - offset)
        return CabBad;
    offset += start;
    while (n) {
        unsigned index = offset / Chunk;
        unsigned base = index * Chunk;
        if (cached != index + 1) {
            u8 digest[32];
            unsigned have = page_bytes(base);
            if (!fetch(0, base, cache, have))
                return CabIo;
            block_digest(have, digest);
            for (unsigned i = 0; i < 32; ++i)
                if (digest[i] != hashes[index][i])
                    return CabCheck;
            cached = index + 1;
        }
        unsigned within = offset - base;
        unsigned part = n < Chunk - within ? n : Chunk - within;
        memcpy(to, cache + within, part);
        to += part;
        offset += part;
        n -= part;
    }
    return 0;
}
typedef struct {
    unsigned begin, end, sent, copy;
    Sha256 digest;
} Destination;
static u32 receive(void *context, unsigned offset, const u8 *data, unsigned n) {
    Destination *to = context;
    if (offset >= to->end || offset + n <= to->begin)
        return 0;
    unsigned first = offset < to->begin ? to->begin - offset : 0;
    unsigned end = n < to->end - offset ? n : to->end - offset;
    n = end - first;
    data += first;
    if (offset + first != to->begin + to->sent)
        return CabBad;
    to->sent += n;
    if (!to->copy)
        sha256_feed(&to->digest, data, n);
    else {
        while (n) {
            long done = call(Write, 1, data, n);
            if (done == -4)
                continue;
            if (done <= 0 || (u64)done > n)
                return CabIo;
            data += done;
            n -= done;
        }
    }
    return CabOk;
}
static int expand_frame(void *context, const u8 *data, unsigned n, u8 *out, unsigned raw, int last) {
    return lzx_frame(context, data, n, out, raw, last);
}
#include "archivecabinet.h"
static void visit(unsigned extent, unsigned member, unsigned bytes, const char *pin, int copy) {
    cached = 0;
    u32 status = CabOk;
    if (stream_key)
        member = embedded_member();
    else
        status = cab_open_range(&cabinet, read_archive, 0, extent, ArchiveLimit, 1);
    if (status)
        quit(status);
    if (!member || member > cabinet.count || cabinet.members[member - 1].length != bytes)
        quit(5);
    unsigned offset = cabinet.members[member - 1].offset;
    Destination out = {.begin = offset, .end = offset + bytes, .copy = copy};
    sha256_begin(&out.digest);
    if (cabinet.compression > 1) {
        if (!lzx_start(&lzx, cabinet.compression >> 8))
            quit(CabUnknown);
        status = cab_frames(&cabinet, receive, &out, packet, sizeof packet, expand_frame, &lzx);
    } else
        status = cab_extract(&cabinet, receive, &out);
    if (status)
        quit(status);
    if (out.sent != bytes || (!copy && !agrees(&out.digest, pin)))
        quit(6);
}
void boot(u64 *args) {
    // The reader is a separate, bounded operator tool. No additional CPU,
    // memory, file descriptors or syscalls are granted to the runtime.
    if (!prepare_process() || !close_extra_files() || !cap_resource(0, 32) ||
        !cap_resource(9, 32ul << 20) || !descriptors(44, ArchiveLimit, 1) || !protect())
        quit(3);
    discard_host_environment(args);
    if (args[0] != 7 && args[0] != 8)
        quit(2);
    int copy = args[0] == 8;
    if (copy && !cab_same((const u8 *)args[8], (const u8 *)"--copy"))
        quit(2);
    unsigned extent = 0, member = 0;
    if (cab_same((const u8 *)args[3], (const u8 *)"--msi")) {
        if (size < 1536 || size > CfMax || size % 512)
            quit(2);
        stream_key = (const u8 *)args[4];
        member_key = (const u8 *)args[5];
    } else {
        start = number((const char *)args[3]);
        extent = number((const char *)args[4]);
        member = number((const char *)args[5]);
    }
    unsigned bytes = number((const char *)args[6]);
    if (!bytes || (!member && !stream_key) || start >= size || extent > size - start)
        quit(2);
    if (!index_archive((const char *)args[2]))
        quit(4);
    visit(extent, member, bytes, (const char *)args[7], 0);
    if (copy)
        visit(extent, member, bytes, (const char *)args[7], 1);
    quit(0);
}
