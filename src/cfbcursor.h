// Range reader for an untrusted MS-CFB medium. Verify the allocation graph
// traversed by the requested stream, without reading unrelated streams.
// This is not a certificate of integrity of the rest of the document.
enum {
    CfMax = 256 * 1024 * 1024,
    CfSectors = CfMax / 512,
    CfFats = CfSectors / 128,
    CfLinks = 2048,
    CfDiFat = 0xfffffffcu,
    CfCredit = 49152
};
typedef u32 (*CfbFetch)(void *, u32, u8 *, u32);
typedef struct {
    u32 ids[CfLinks], next, used, length;
} CfbChain;
typedef struct {
    CfbFetch fetch;
    void *arg;
    unsigned bytes, calls, size, sector, sectors, fats, divided, firstChild, miniCount;
    int io, limit, missing;
    u8 taken[CfSectors / 8], checked[CfFats / 8], minis[CfLinks * 4096 / 64 / 8];
    u32 fat[CfFats];
    CfbChain directory, miniFat, miniStream;
    // A direct-mapped worker cache preserves the byte budget across queries.
    // The full directory id is checked on every hit. Entry zero is the root.
    u32 keys[128];
    u8 entries[128][128];
    // Only Mini FAT words are eligible, never stream bytes. Unspent
    // transfer credit comes from coalesced reads and word cache hits.
    u32 saved, links_at, links_size;
    u8 links[32];
    u32 fat_at, fat_size;
    u8 fat_words[32];
} CfbCursor;
static int cf_charge(CfbCursor *c, u32 n) {
    if (c->calls >= 2048 || c->bytes >= CfCredit || n >= CfCredit - c->bytes) {
        c->limit = 1;
        return 0;
    }
    c->calls++;
    c->bytes += n + 1;
    if (!n) // An adjacent read shared its predecessor's transfer.
        ++c->saved;
    return 1;
}
static int cf_transfer(CfbCursor *c, u32 off, u8 *p, u32 n) {
    u32 size = c->fetch(c->arg, off, p, n);
    if (!size || (c->size && c->size != size)) {
        c->io = 1;
        return 0;
    }
    c->size = size;
    return 1;
}
static int cf_get(CfbCursor *c, u32 off, u8 *p, u32 n) {
    if (!n || n > 4096 || (c->size && (off > c->size || n > c->size - off)) || !cf_charge(c, n))
        return 0;
    return cf_transfer(c, off, p, n);
}
// A link remains a separate logical access even when its bytes are here.
// Physical bytes + request count never exceeds the logical charge. A miss
// stops at the current allocation sector and at the final mini sector.
static int cf_mini_word(CfbCursor *c, u32 off, u32 index, u8 *p, unsigned available) {
    if (index >= c->miniCount || available < 4 || off > c->size || c->size - off < 4 ||
        !cf_charge(c, 4))
        return 0;
    u32 at = off - c->links_at;
    if (c->links_size >= 4 && at <= c->links_size - 4) {
        memcpy(p, c->links + at, 4);
        c->saved += 5;
        return 1;
    }
    unsigned words = sizeof c->links / 4;
    if (words > c->miniCount - index)
        words = c->miniCount - index;
    if (words > available / 4)
        words = available / 4;
    if (words > 1 + c->saved / 4)
        words = 1 + c->saved / 4;
    if (words == 1)
        return cf_transfer(c, off, p, 4);
    unsigned n = 4 * words;
    if (n > c->size - off)
        return 0;
    c->links_size = 0;
    c->saved -= n - 4;
    if (!cf_transfer(c, off, c->links, n))
        return 0;
    c->links_at = off;
    c->links_size = n;
    memcpy(p, c->links, 4);
    return 1;
}
static int cf_take(u8 *bits, unsigned n) {
    unsigned mask = 1u << (n & 7);
    if (bits[n / 8] & mask)
        return 0;
    bits[n / 8] |= mask;
    return 1;
}
static int cf_reserve(CfbCursor *c, u32 n) {
    return n < c->sectors && cf_take(c->taken, n);
}
static int cf_fat_word(CfbCursor *c, u32 n, u32 *out) {
    if (n >= c->sectors)
        return 0;
    u32 index = n / c->divided;
    if (index >= c->fats)
        return 0;
    u32 off = (c->fat[index] + 1) * c->sector + (n % c->divided) * 4;
    if (off > c->size || c->size - off < 4 || !cf_charge(c, 4))
        return 0;
    u32 at = off - c->fat_at;
    if (c->fat_size >= 4 && at <= c->fat_size - 4) {
        *out = decode(c->fat_words + at, 4);
        c->saved += 5;
        return 1;
    }
    // Only allocation metadata is read ahead, within this FAT sector
    // and the last valid sector ID. Every link retains its logical
    // charge. Saved transfer credit pays for unused prefetched words.
    unsigned words = sizeof c->fat_words / 4;
    if (words > c->divided - n % c->divided)
        words = c->divided - n % c->divided;
    if (words > c->sectors - n)
        words = c->sectors - n;
    if (words > 1 + c->saved / 4)
        words = 1 + c->saved / 4;
    unsigned bytes = 4 * words;
    if (bytes > c->size - off)
        return 0;
    c->fat_size = 0;
    c->saved -= bytes - 4;
    if (!cf_transfer(c, off, c->fat_words, bytes))
        return 0;
    c->fat_at = off;
    c->fat_size = bytes;
    *out = decode(c->fat_words, 4);
    return 1;
}
static int cf_next(CfbCursor *c, u32 n, u32 *next) {
    if (!cf_fat_word(c, n, next))
        return 0;
    // Follow the FAT's own allocation markers, including non-local ones.
    while (cf_take(c->checked, n / c->divided)) {
        n = c->fat[n / c->divided];
        u32 mark;
        if (!cf_fat_word(c, n, &mark) || mark != CfbFat)
            return 0;
    }
    return 1;
}
static int cf_difat(CfbCursor *c, const u8 *header) {
    u32 fatCount = decode(header + 44, 4), next = decode(header + 68, 4);
    if (!fatCount || fatCount > CfFats || fatCount > c->sectors ||
        fatCount * c->divided < c->sectors)
        return 0;
    unsigned slots = c->divided - 1;
    unsigned count = fatCount <= 109 ? 0 : (fatCount - 109 + slots - 1) / slots;
    u32 difat[32];
    if (count > 32 || decode(header + 72, 4) != count)
        return 0;
    u8 data[4096];
    for (unsigned part = 0; part <= count; part++) {
        const u8 *p = header + 76;
        if (part) {
            difat[part - 1] = next;
            if (!cf_reserve(c, next) || !cf_get(c, (next + 1) * c->sector, data, c->sector))
                return 0;
            next = decode(data + c->sector - 4, 4);
            p = data;
        }
        for (unsigned i = 0; i < (part ? slots : 109); i++) {
            u32 n = decode(p + 4 * i, 4);
            if (c->fats == fatCount) {
                if (n != CfbFree)
                    return 0;
            } else {
                if (!cf_reserve(c, n))
                    return 0;
                c->fat[c->fats++] = n;
            }
        }
    }
    if (c->fats != fatCount || next != CfbEnd)
        return 0;
    for (unsigned i = 0; i < count; i++) {
        u32 marker;
        if (!cf_next(c, difat[i], &marker) || marker != CfDiFat)
            return 0;
    }
    return 1;
}
// All positions in a chain are measured in bytes. Keep the endpoints
// already resolved so a second visit cannot steal a sector from another chain.
static int cf_chain(CfbCursor *c, CfbChain *chain, unsigned pos, u8 *p, unsigned size) {
    unsigned id = pos / c->sector, off = pos % c->sector;
    if (id >= CfLinks) {
        c->limit = 1;
        return 0;
    }
    if (size > c->sector - off || id >= chain->length)
        return 0;
    while (id >= chain->used) {
        u32 n = chain->next;
        if (!cf_reserve(c, n) || !cf_next(c, n, &chain->next))
            return 0;
        chain->ids[chain->used++] = n;
        if (chain->next != CfbEnd && chain->next >= c->sectors)
            return 0;
        if (chain->length != CfbFree && ((chain->used == chain->length) != (chain->next == CfbEnd)))
            return 0;
    }
    unsigned physical = (chain->ids[id] + 1) * c->sector + off;
    if (chain == &c->miniFat && size == 4 && !(pos & 3))
        return cf_mini_word(c, physical, pos / 4, p, c->sector - off);
    return cf_get(c, physical, p, size);
}
static int cf_open(CfbCursor *c, CfbFetch fetch, void *arg, u8 *root) {
    memset(c, 0, sizeof(*c));
    c->fetch = fetch;
    c->arg = arg;
    u8 h[4096];
    if (!cf_get(c, 0, h, 512) || c->size > CfMax || decode(h, 8) != 0xe11ab1a1e011cfd0ull ||
        !cfb_zeros(h + 8, 16) || decode(h + 28, 2) != 0xfffe || decode(h + 32, 2) != 6 ||
        !cfb_zeros(h + 34, 6) || decode(h + 56, 4) != 4096)
        return 0;
    unsigned v = decode(h + 26, 2);
    if ((v != 3 && v != 4) || decode(h + 30, 2) != (v == 3 ? 9 : 12))
        return 0;
    c->sector = v == 3 ? 512 : 4096;
    c->divided = c->sector / 4;
    if (c->size < 3 * c->sector || c->size % c->sector ||
        (v == 4 && (!cf_get(c, 512, h + 512, 3584) || !cfb_zeros(h + 512, 3584))))
        return 0;
    c->sectors = c->size / c->sector - 1;
    if (!cf_difat(c, h))
        return 0;
    unsigned dirs = decode(h + 40, 4);
    if (dirs > c->sectors || ((v == 3) != (dirs == 0)))
        return 0;
    c->directory.next = decode(h + 48, 4);
    c->directory.length = v == 3 ? CfbFree : dirs;
    c->miniFat.next = decode(h + 60, 4);
    c->miniFat.length = decode(h + 64, 4);
    if (c->miniFat.length > c->sectors ||
        (c->miniFat.length ? c->miniFat.next >= c->sectors : c->miniFat.next != CfbEnd))
        return 0;
    if (!cf_chain(c, &c->directory, 0, root, 128))
        return 0;
    const u16 name[] = u"Root Entry";
    if (decode(root + 64, 2) != sizeof(name) || root[66] != 5 || root[67] > 1 ||
        decode(root + 68, 4) != CfbFree || decode(root + 72, 4) != CfbFree)
        return 0;
    for (unsigned i = 0; i < sizeof(name); i += 2)
        if (decode(root + i, 2) != name[i / 2])
            return 0;
    c->firstChild = decode(root + 76, 4);
    u64 size = decode(root + 120, 8);
    if (size > c->size || size % 64 || size / 64 > c->miniFat.length * c->divided)
        return 0;
    c->miniCount = size / 64;
    c->miniStream.next = decode(root + 116, 4);
    c->miniStream.length = (size + c->sector - 1) / c->sector;
    return size ? c->miniStream.next < c->sectors : c->miniStream.next == CfbEnd;
}
static int cf_node(CfbCursor *c, u32 id, u8 *leaf) {
    if (!id || id >= c->size / 128)
        return 0;
    unsigned slot = id % 128;
    if (c->keys[slot] != id) {
        c->keys[slot] = 0;
        if (!cf_chain(c, &c->directory, id * 128, c->entries[slot], 128))
            return 0;
        c->keys[slot] = id;
    }
    memcpy(leaf, c->entries[slot], 128);
    return 1;
}
static int cf_entry(CfbCursor *c, const u16 *name, unsigned units, u8 *leaf) {
    u8 label[66] = {0}, low[66] = {0}, high[66] = {0};
    if (!units || units > 31)
        return 0;
    for (unsigned i = 0; i < units; i++)
        encode(label + 2 * i, 2, name[i]);
    encode(label + 64, 2, (units + 1) * 2);
    if (!cfb_valid_name(label))
        return 0;
    u32 id = c->firstChild;
    int red = 0;
    // MS-CFB 2.6.4 allows all-black, unbalanced trees. Each comparison
    // consumes one 128-byte fetch from the same byte and call budget.
    // The strict bounds below also reject returning to a previous node.
    for (;;) {
        if (id == CfbFree) {
            c->missing = 1;
            return 0;
        }
        if (!cf_node(c, id, leaf) || (leaf[66] != 1 && leaf[66] != 2) || leaf[67] > 1 ||
            (red && !leaf[67]) || !cfb_valid_name(leaf) || (low[64] && !cfb_less(low, leaf)) ||
            (high[64] && !cfb_less(leaf, high)))
            return 0;
        red = !leaf[67];
        int left = cfb_less(label, leaf);
        if (!left && !cfb_less(leaf, label))
            return leaf[66] == 2 && decode(leaf + 76, 4) == CfbFree && cfb_zeros(leaf + 80, 36);
        memcpy(left ? high : low, leaf, 66);
        id = decode(leaf + (left ? 68 : 72), 4);
    }
}
// A mini stream can be fragmented, shared illegally, cyclic or end
// mid-sector. Resolve every Mini FAT link separately. Combine only bytes
// that were requested and are adjacent within one regular sector. Keep
// the same logical operation and byte limits as individual 64-byte reads.
static int cf_read_mini(CfbCursor *c, u32 n, u8 *out, unsigned bytes) {
    if (bytes >= 4096 || (c->sector != 512 && c->sector != 4096))
        return 0;
    unsigned start = 0, span = 0;
    while (bytes) {
        u8 word[4];
        if (n >= c->miniCount || n >= sizeof(c->minis) * 8 || !cf_take(c->minis, n) ||
            !cf_chain(c, &c->miniFat, n * 4, word, 4))
            return 0;
        unsigned offset = n * 64;
        if (span && (start + span != offset || offset % c->sector == 0)) {
            if (!cf_chain(c, &c->miniStream, start, out, span))
                return 0;
            out += span;
            span = 0;
        }
        if (!span)
            start = offset;
        else if (!cf_charge(c, 0))
            return 0;
        unsigned used = bytes > 64 ? 64 : bytes;
        span += used;
        bytes -= used;
        n = decode(word, 4);
    }
    return n == CfbEnd && (!span || cf_chain(c, &c->miniStream, start, out, span));
}
static int cf_read(CfbCursor *c, const u16 *name, unsigned units, u8 *out, unsigned capacity,
                   unsigned *size) {
    u8 leaf[128];
    c->missing = 0;
    if (!cf_entry(c, name, units, leaf))
        return 0;
    u64 bytes = decode(leaf + 120, 8);
    if (bytes > c->size)
        return 0;
    if (bytes > capacity) {
        c->limit = 1;
        return 0;
    }
    *size = bytes;
    u32 n = decode(leaf + 116, 4);
    if (bytes < 4096)
        return cf_read_mini(c, n, out, bytes);
    while (bytes) {
        unsigned chunk = bytes > c->sector ? c->sector : bytes;
        if (!cf_reserve(c, n) || !cf_get(c, (n + 1) * c->sector, out, chunk) ||
            !cf_next(c, n, &n))
            return 0;
        out += chunk;
        bytes -= chunk;
    }
    return n == CfbEnd;
}
