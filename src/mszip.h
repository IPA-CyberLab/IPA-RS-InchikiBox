// RFC 1951 and MS-MCI. The tree is local to one DEFLATE block, and the
// 32 KiB history belongs to one cabinet folder. No host library or guest
// pointer participates. Only complete MSZIP blocks advance the dictionary.
enum { ZipWindow = 32768, ZipInput = ZipWindow + 12, ZipFast = 9, ZipCodes = 288 };
typedef struct {
    u16 quick[1 << ZipFast];
    u16 count[16], first[16], base[16], symbols[ZipCodes];
} ZipTree;
typedef struct {
    u8 history[ZipWindow];
    unsigned valid;
    ZipTree letters, distances;
} ZipState;
typedef struct {
    const u8 *p;
    unsigned left, value, bits, bad;
} ZipReader;
static inline void zip_fill(ZipReader *r, unsigned n) {
    while (r->bits < n && r->left) {
        r->value |= (u32)*r->p++ << r->bits;
        r->bits += 8;
        r->left--;
    }
}
static inline unsigned zip_take(ZipReader *r, unsigned n) {
    zip_fill(r, n);
    if (n > r->bits) {
        r->bad = 1;
        return 0;
    }
    unsigned v = r->value & ((1u << n) - 1);
    r->bits -= n;
    r->value >>= n;
    return v;
}
enum { ZipLengths, ZipLiteral, ZipDistance };
static int zip_make(ZipTree *t, const u8 *lengths, unsigned n, int kind) {
    if (n > ZipCodes)
        return 0;
    memset(t, 0, sizeof(*t));
    unsigned assigned = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned k = lengths[i];
        if (k > 15)
            return 0;
        if (k) {
            t->count[k]++;
            assigned++;
        }
    }
    if (!assigned)
        return kind == ZipDistance;
    unsigned code = 0, total = 0;
    u16 next[16];
    for (unsigned k = 1; k <= 15; k++) {
        code = (code + t->count[k - 1]) << 1;
        if (code + t->count[k] > (1u << k))
            return 0;
        t->first[k] = code;
        t->base[k] = next[k] = total;
        total += t->count[k];
    }
    // A single one-bit literal or distance symbol is the only admitted
    // incomplete alphabet. An all-zero distance tree cannot decode a match.
    if (code + t->count[15] != (1u << 15) && (kind == ZipLengths || assigned != 1 || !t->count[1]))
        return 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned k = lengths[i];
        if (!k)
            continue;
        unsigned at = next[k]++;
        t->symbols[at] = i;
        if (k > ZipFast)
            continue;
        unsigned prefix = t->first[k] + at - t->base[k], reversed = 0;
        // Huffman bits arrive MSB-first in an LSB-first bit container.
        for (unsigned j = 0; j < k; j++)
            reversed = (reversed << 1) | ((prefix >> j) & 1);
        for (unsigned j = reversed; j < (1u << ZipFast); j += 1u << k)
            t->quick[j] = (k << 9) | i;
    }
    return 1;
}
static inline unsigned zip_symbol(ZipReader *r, const ZipTree *t) {
    zip_fill(r, ZipFast);
    unsigned x = t->quick[r->value & ((1u << ZipFast) - 1)];
    if (x && (x >> 9) <= r->bits) {
        r->bits -= x >> 9;
        r->value >>= x >> 9;
        return x & 511;
    }
    zip_fill(r, 15);
    unsigned prefix = 0;
    for (unsigned k = 1; k <= 15 && k <= r->bits; k++) {
        prefix = (prefix << 1) | ((r->value >> (k - 1)) & 1);
        unsigned offset = prefix - t->first[k];
        if (offset < t->count[k]) {
            r->value >>= k;
            r->bits -= k;
            return t->symbols[t->base[k] + offset];
        }
    }
    r->bad = 1;
    return ~0u;
}
static int zip_fixed(ZipState *z) {
    u8 lengths[288];
    for (unsigned i = 0; i < 288; i++)
        lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    if (!zip_make(&z->letters, lengths, 288, ZipLiteral))
        return 0;
    memset(lengths, 5, 32);
    return zip_make(&z->distances, lengths, 32, ZipDistance);
}
static int zip_dynamic(ZipState *z, ZipReader *r) {
    static const u8 order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    unsigned nl = 257 + zip_take(r, 5);
    unsigned nd = 1 + zip_take(r, 5);
    unsigned nc = 4 + zip_take(r, 4);
    if (nl > 286 || r->bad)
        return 0;
    u8 alphabet[19] = {0}, lengths[286 + 32];
    for (unsigned i = 0; i < nc; i++)
        alphabet[order[i]] = zip_take(r, 3);
    if (r->bad || !zip_make(&z->letters, alphabet, 19, ZipLengths))
        return 0;
    unsigned total = nl + nd;
    for (unsigned i = 0; i < total;) {
        unsigned ch = zip_symbol(r, &z->letters), repeat = 1;
        if (ch == 16) {
            if (!i)
                return 0;
            ch = lengths[i - 1];
            repeat = 3 + zip_take(r, 2);
        } else if (ch == 17 || ch == 18) {
            repeat = ch == 17 ? 3 + zip_take(r, 3) : 11 + zip_take(r, 7);
            ch = 0;
        }
        if (ch > 15 || r->bad || repeat > total - i)
            return 0;
        memset(lengths + i, ch, repeat);
        i += repeat;
    }
    return lengths[256] && zip_make(&z->letters, lengths, nl, ZipLiteral) &&
           zip_make(&z->distances, lengths + nl, nd, ZipDistance);
}
static int zip_codes(ZipState *z, ZipReader *r, u8 *out, unsigned *produced, unsigned capacity) {
    unsigned at = *produced;
    for (;;) {
        unsigned ch = zip_symbol(r, &z->letters);
        if (ch < 256) {
            if (at == capacity)
                return 0;
            out[at++] = ch;
            continue;
        }
        if (ch == 256) {
            *produced = at;
            return 1;
        }
        if (ch > 285)
            return 0;
        unsigned index = ch - 257, length;
        if (index < 8)
            length = 3 + index;
        else if (ch == 285)
            length = 258;
        else {
            unsigned extra = index / 4 - 1;
            length = 3 + ((4 + (index & 3)) << extra) + zip_take(r, extra);
            if (length > 257)
                return 0;
        }
        unsigned code = zip_symbol(r, &z->distances);
        if (code >= 30)
            return 0;
        unsigned distance = code + 1;
        if (code >= 4) {
            unsigned extra = code / 2 - 1;
            distance = 1 + ((2 + (code & 1)) << extra) + zip_take(r, extra);
        }
        if (r->bad || length > capacity - at || distance > at + z->valid)
            return 0;
        // A match can start in the prior block, cross over to the current
        // one, and repeat bytes just written by this same match.
        if (at < distance) {
            unsigned n = distance - at;
            if (n > length)
                n = length;
            memcpy(out + at, z->history + z->valid + at - distance, n);
            at += n;
            length -= n;
        }
        if (length) {
            if (distance == 1) {
                memset(out + at, out[at - 1], length);
                at += length;
            } else {
                while (length--) {
                    out[at] = out[at - distance];
                    at++;
                }
            }
        }
    }
}
static int mszip(ZipState *z, const u8 *source, unsigned bytes, u8 *out, unsigned expected) {
    if (bytes < 4 || bytes > ZipInput || expected > ZipWindow || source[0] != 'C' ||
        source[1] != 'K' || z->valid > ZipWindow)
        return 0;
    ZipReader r = {.p = source + 2, .left = bytes - 2};
    unsigned final = 0, at = 0;
    while (!final) {
        final = zip_take(&r, 1);
        unsigned type = zip_take(&r, 2);
        if (type == 3 || r.bad)
            return 0;
        if (!type) {
            zip_take(&r, r.bits & 7);
            unsigned n = zip_take(&r, 16);
            if ((n ^ zip_take(&r, 16)) != 0xffff || r.bad || n > expected - at)
                return 0;
            for (unsigned i = 0; i < n; i++)
                out[at++] = zip_take(&r, 8);
            if (r.bad)
                return 0;
        } else {
            if (!(type == 1 ? zip_fixed(z) : zip_dynamic(z, &r)) ||
                !zip_codes(z, &r, out, &at, expected))
                return 0;
        }
    }
    if (r.bad || r.left || r.bits >= 8 || at != expected)
        return 0;
    unsigned keep = z->valid;
    if (keep > ZipWindow - at)
        keep = ZipWindow - at;
    if (keep && keep != z->valid)
        memmove(z->history, z->history + z->valid - keep, keep);
    memcpy(z->history + keep, out, at);
    z->valid = keep + at;
    return 1;
}
