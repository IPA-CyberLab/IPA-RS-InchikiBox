// RFC 1951 and MS-MCI. The tree is local to one DEFLATE block, and the
// 32 KiB history belongs to one cabinet folder. No host library or guest
// pointer participates. Only complete MSZIP blocks advance the dictionary.
enum { ZipWindow = 32768, ZipInput = ZipWindow + 12, ZipFast = 11, ZipCodes = 288 };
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
    // Callers ask for at most 16 bits. A two-byte refill can therefore
    // leave at most 31 live bits, and never reads across the input end.
    if (r->bits < n && r->left >= 2) {
        r->value |= (u32)decode(r->p, 2) << r->bits;
        r->bits += 16;
        r->p += 2;
        r->left -= 2;
    } else if (r->bits < n && r->left) {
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
        unsigned prefix = t->first[k] + at - t->base[k];
        // Huffman codes are MSB-first inside the LSB-first bit stream.
        unsigned reversed = __builtin_bitreverse16((u16)prefix) >> (16 - k);
        for (unsigned j = reversed; j < (1u << ZipFast); j += 1u << k)
            t->quick[j] = (k << 9) | i;
    }
    return 1;
}
// A token stores the prefix width above the nine-bit symbol. Width zero
// is invalid. The caller validates the width against the actual input.
static inline unsigned zip_token(u64 bits, const ZipTree *tree) {
    unsigned k = tree->quick[bits & ((1u << ZipFast) - 1)];
    if (k)
        return k;
    unsigned all = __builtin_bitreverse16((u16)bits);
    for (unsigned width = ZipFast + 1; width <= 15; width++) {
        unsigned delta = (all >> (16 - width)) - tree->first[width];
        if (delta < tree->count[width])
            return (width << 9) | tree->symbols[tree->base[width] + delta];
    }
    return 511;
}
static inline unsigned zip_symbol(ZipReader *r, const ZipTree *t) {
    zip_fill(r, 15);
    unsigned x = zip_token(r->value, t);
    unsigned width = x >> 9;
    if (!width || width > r->bits) {
        r->bad = 1;
        return ~0u;
    }
    r->bits -= width;
    r->value >>= width;
    return x & 511;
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
// A complete RFC 1951 token pair fits in 15+5+15+13 bits. Use an
// unaligned little-endian window. Even at a seven bit starting offset,
// eight bytes suffice. The final short window is never over-read.
static int zip_codes(ZipState *z, ZipReader *r, u8 *restrict out, unsigned *produced,
                     unsigned capacity) {
    static const struct {
        u16 base, extra;
    } lengths[29] = {{3, 0},   {4, 0},   {5, 0},   {6, 0},   {7, 0},  {8, 0},  {9, 0},  {10, 0},
                     {11, 1},  {13, 1},  {15, 1},  {17, 1},  {19, 2}, {23, 2}, {27, 2}, {31, 2},
                     {35, 3},  {43, 3},  {51, 3},  {59, 3},  {67, 4}, {83, 4}, {99, 4}, {115, 4},
                     {131, 5}, {163, 5}, {195, 5}, {227, 5}, {258, 0}},
      distances[30] = {{1, 0},     {2, 0},     {3, 0},     {4, 0},      {5, 1},      {7, 1},
                       {9, 2},     {13, 2},    {17, 3},    {25, 3},     {33, 4},     {49, 4},
                       {65, 5},    {97, 5},    {129, 6},   {193, 6},    {257, 7},    {385, 7},
                       {513, 8},   {769, 8},   {1025, 9},  {1537, 9},   {2049, 10},  {3073, 10},
                       {4097, 11}, {6145, 11}, {8193, 12}, {12289, 12}, {16385, 13}, {24577, 13}};
    // Rewind only the bytes held by the reader, including the partial
    // first byte. On EOB put the remainder back for the next block.
    if (r->bad)
        return 0;
    unsigned back = (r->bits + 7) / 8;
    unsigned size = r->left + back;
    const u8 *src = r->p - back;
    unsigned pos = (-r->bits) & 7, at = *produced;
    for (;;) {
        unsigned start = pos >> 3;
        if (start >= size)
            return 0;
        unsigned left = size - start;
        u64 bits = (left >= 8 ? decode(src + start, 8) : decode(src + start, left)) >> (pos & 7);
        unsigned code = zip_token(bits, &z->letters);
        unsigned ch = code & 511;
        pos += code >> 9;
        if (ch < 256) {
            if (at >= capacity)
                return 0;
            out[at++] = ch;
            continue;
        }
        if (ch == 256)
            break;
        if (ch > 285)
            return 0;
        bits >>= code >> 9;
        unsigned index = ch - 257;
        unsigned extra = lengths[index].extra;
        unsigned length = lengths[index].base + (bits & ((1u << extra) - 1));
        pos += extra;
        bits >>= extra;
        unsigned dist = zip_token(bits, &z->distances);
        unsigned dc = dist & 511;
        if (dc >= 30 || (ch == 284 && length == 258))
            return 0;
        extra = distances[dc].extra;
        unsigned distance = distances[dc].base + ((bits >> (dist >> 9)) & ((1u << extra) - 1));
        pos += (dist >> 9) + extra;
        if (length > capacity - at || distance > at + z->valid)
            return 0;
        // A short non-overlapping match fits in a single load/store.
        // Both spans stay inside this block, even for the last match.
        // The unused suffix is overwritten before it can become history.
        if (distance >= 8 && distance <= at && length <= 8 && capacity - at >= 8) {
            __builtin_memcpy(out + at, out + at - distance, 8);
            at += length;
            continue;
        }
        if (at < distance) {
            unsigned n = distance - at;
            if (n > length)
                n = length;
            memcpy(out + at, z->history + (z->valid - (distance - at)), n);
            at += n;
            length -= n;
        }
        if (length) {
            if (distance == 1) {
                memset(out + at, out[at - 1], length);
                at += length;
            } else {
                // A two- or four-byte period fits in a register. Read
                // only the validated seed, then repeat complete words.
                // This also works after a match crossed the history edge.
                if ((distance == 2 || distance == 4) && length >= 8) {
                    u64 pattern;
                    if (distance == 2)
                        pattern = decode(out + at - 2, 2) * 0x0001000100010001ul;
                    else {
                        pattern = decode(out + at - 4, 4);
                        pattern |= pattern << 32;
                    }
                    do {
                        encode(out + at, 8, pattern);
                        at += 8;
                        length -= 8;
                    } while (length >= 8);
                }
                if (distance >= 8) {
                    while (length >= 8) {
                        __builtin_memcpy(out + at, out + at - distance, 8);
                        at += 8;
                        length -= 8;
                    }
                }
                while (length--) {
                    out[at] = out[at - distance];
                    at++;
                }
            }
        }
    }
    if (pos > size * 8)
        return 0;
    *produced = at;
    unsigned past = (pos + 7) >> 3;
    r->p = src + past;
    r->left = size - past;
    r->bits = (-pos) & 7;
    r->value = r->bits ? r->p[-1] >> (8 - r->bits) : 0;
    return 1;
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
            // LEN and NLEN end on a byte boundary. The refill can
            // already hold bytes of this block or even the next header.
            // Consume just the buffered prefix, then copy the real span.
            if (r.bits % 8 || n > r.bits / 8 + r.left)
                return 0;
            while (n && r.bits) {
                out[at++] = zip_take(&r, 8);
                n--;
            }
            if (n) {
                memcpy(out + at, r.p, n);
                at += n;
                r.p += n;
                r.left -= n;
            }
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
