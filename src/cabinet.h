#pragma once
#include "mszip.h"
// MS-CAB 1.3. A single complete folder with identifier keys. The caller
// must validate the keys against the MSI File table. Never join a cabinet
// member's name to a host or guest path. A sink must keep output private
// until the final length and all remaining blocks have been checked.
enum {
    CabFiles = 64,
    CabName = 72,
    CabHeader = 8192,
    CabLimit = 256 * 1024 * 1024,
    CabOk = 0,
    CabBad = 13,
    CabUnknown = 50,
    CabIo = 30,
    CabCheck = 23
};
typedef u32 (*CabRead)(void *, unsigned, u8 *, unsigned);
typedef u32 (*CabStore)(void *, unsigned, const u8 *, unsigned);
typedef struct {
    unsigned offset, length, key;
} CabMember;
typedef struct {
    void *source;
    CabRead read;
    unsigned size, count, blocks, compression, position, unpacked, block;
    CabMember members[CabFiles];
    u8 head[CabHeader], packet[ZipInput], buffer[ZipWindow];
    ZipState zip;
} Cabinet;
static u32 cab_memory(void *src, unsigned offset, u8 *dest, unsigned n) {
    memcpy(dest, (const u8 *)src + offset, n);
    return 0;
}
static int cab_identifier(u8 ch, int first) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' ||
           (!first && ((ch >= '0' && ch <= '9') || ch == '.'));
}
static int cab_same(const u8 *a, const u8 *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
// Only the separate offline archive reader opts into LZX and a larger
// input. The normal MSI path retains the original limit and codecs.
static u32 cab_open_range(Cabinet *c, CabRead read, void *source, u32 bytes, unsigned limit,
                          int lzx) {
    if (!read || bytes < 44 || bytes > limit)
        return CabBad;
    c->read = read;
    c->source = source;
    c->size = bytes;
    c->zip.valid = 0;
    c->block = 0;
    unsigned have = bytes < CabHeader ? bytes : CabHeader;
    u8 *h = c->head;
    u32 err = read(source, 0, h, have);
    if (err)
        return err;
    if (decode(h, 4) != 0x4643534d || decode(h + 4, 4) || decode(h + 8, 4) != bytes ||
        decode(h + 12, 4) || decode(h + 20, 4))
        return CabBad;
    unsigned flags = decode(h + 30, 2);
    if (decode(h + 24, 2) != 0x0103 || decode(h + 26, 2) != 1 || (flags & ~4u) || decode(h + 34, 2))
        return CabUnknown;
    c->count = decode(h + 28, 2);
    if (!c->count || c->count > CabFiles)
        return CabUnknown;
    unsigned folder = 36, extra = 0;
    if (flags & 4) {
        folder = 40 + decode(h + 36, 2);
        extra = h[38];
        if (h[39])
            return CabUnknown;
    }
    unsigned at = decode(h + 16, 4);
    if (at < folder + 8 + extra || at >= bytes)
        return CabBad;
    if (at >= have)
        return CabUnknown;
    c->position = decode(h + folder, 4);
    c->blocks = decode(h + folder + 4, 2);
    c->compression = decode(h + folder + 6, 2);
    if (!c->blocks || c->position >= bytes || c->position <= at ||
        c->blocks > (bytes - c->position) / 9)
        return CabBad;
    if (c->compression > 1 &&
        (!lzx || (c->compression & 0xe0ff) != 3 || (c->compression >> 8) < 15 ||
         (c->compression >> 8) > 21))
        return CabUnknown;
    unsigned end = c->position < have ? c->position : have;
    unsigned total = 0;
    for (unsigned i = 0; i < c->count; i++) {
        if (at > end || end - at < 18)
            return CabBad;
        u32 size = decode(h + at, 4);
        if (decode(h + at + 4, 4) != total || size > limit - total)
            return CabBad;
        if (decode(h + at + 8, 2) || (decode(h + at + 14, 2) & ~0xa7u))
            return CabUnknown;
        at += 16;
        c->members[i] = (CabMember){total, size, at};
        unsigned start = at;
        while (at < end && h[at]) {
            if (at - start >= CabName || !cab_identifier(h[at], at == start))
                return CabBad;
            at++;
        }
        if (at == start || at >= end)
            return CabBad;
        for (unsigned j = 0; j < i; j++)
            if (cab_same(h + start, h + c->members[j].key))
                return CabBad;
        at++;
        total += size;
    }
    if (total > (u64)c->blocks * ZipWindow)
        return CabBad;
    c->unpacked = total;
    return 0;
}
static u32 cab_open(Cabinet *c, CabRead read, void *source, u32 bytes) {
    return cab_open_range(c, read, source, bytes, CabLimit, 0);
}
static u32 cab_checksum(const u8 *data, unsigned length) {
    u32 check = 0;
    while (length >= 4) {
        check ^= decode(data, 4);
        data += 4;
        length -= 4;
    }
    u32 tail = 0;
    for (unsigned i = 0; i < length; i++)
        tail = (tail << 8) | data[i];
    return check ^ tail;
}
// cab_open already buffered this prefix. Serve it once even when the
// underlying stream is forward-only and fragmented across CFB sectors.
static u32 cab_read_body(Cabinet *c, unsigned offset, u8 *out, unsigned n) {
    if (offset > c->size || n > c->size - offset)
        return CabBad;
    if (offset < CabHeader) {
        unsigned copy = CabHeader - offset;
        if (copy > n)
            copy = n;
        memcpy(out, c->head + offset, copy);
        out += copy;
        offset += copy;
        n -= copy;
    }
    return n ? c->read(c->source, offset, out, n) : 0;
}
// Validate the CFDATA envelope before passing any bytes to a decoder.
// Both local extraction and a batch use this cursor, including the prefix
// already consumed by the forward-only reader.
static u32 cab_packet(Cabinet *c, unsigned written, u8 *packet, unsigned capacity,
                      unsigned *length, unsigned *plain) {
    if (c->block >= c->blocks || c->position > c->size || c->size - c->position < 8 ||
        written > c->unpacked)
        return CabBad;
    ++c->block;
    u8 header[8];
    u32 err = cab_read_body(c, c->position, header, 8);
    if (err)
        return err;
    c->position += 8;
    unsigned n = decode(header + 4, 2), raw = decode(header + 6, 2);
    if (!n || n > capacity || n > c->size - c->position || !raw || raw > ZipWindow ||
        raw > c->unpacked - written)
        return CabBad;
    err = cab_read_body(c, c->position, packet, n);
    if (err)
        return err;
    c->position += n;
    u32 expected = decode(header, 4);
    if (expected && (cab_checksum(packet, n) ^ decode(header + 4, 4)) != expected)
        return CabCheck;
    *length = n;
    *plain = raw;
    return 0;
}
typedef int (*CabDecoder)(void *, const u8 *, unsigned, u8 *, unsigned, int);
static u32 cab_frames(Cabinet *c, CabStore store, void *dest, u8 *packet, unsigned capacity,
                      CabDecoder decoder, void *state) {
    if (!store || !c->read || c->block || (c->compression > 1 && !decoder))
        return CabBad;
    unsigned written = 0;
    for (unsigned i = 0; i < c->blocks; i++) {
        unsigned n, raw;
        u32 err = cab_packet(c, written, packet, capacity, &n, &raw);
        if (err)
            return err;
        const u8 *output = packet;
        if (c->compression > 1) {
            if (!decoder(state, packet, n, c->buffer, raw, i + 1 == c->blocks))
                return CabBad;
            output = c->buffer;
        } else if (c->compression) {
            if (!mszip(&c->zip, packet, n, c->buffer, raw))
                return CabBad;
            output = c->buffer;
        } else if (raw != n)
            return CabBad;
        err = store(dest, written, output, raw);
        if (err)
            return err;
        written += raw;
    }
    return written == c->unpacked && c->position == c->size ? 0 : CabBad;
}
static u32 cab_extract(Cabinet *c, CabStore store, void *dest) {
    return cab_frames(c, store, dest, c->packet, ZipInput, 0, 0);
}
