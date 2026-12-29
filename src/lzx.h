// Cabinet LZX, not LZX DELTA. One dictionary per folder, one bounded
// input per CFDATA record. Bits run MSB first in little-endian words.
// A decode error invalidates the folder. Never reuse it after an error.
enum {
    LzxFrame = 32768,
    LzxMaxWindow = 1 << 21,
    LzxMain = 256 + 50 * 8,
    LzxLength = 249,
    LzxQuick = 10,
    LzxRaw = 3,
    LzxAligned = 2,
    LzxVerbatim = 1
};
typedef struct {
    const u8 *data;
    unsigned remaining, bits, bad;
    u64 reservoir;
} LzxInput;
typedef struct {
    u16 quick[1 << LzxQuick], count[17], first[17], offset[17], codes[LzxMain];
} LzxCode;
typedef struct {
    unsigned capacity, symbols, recent[3], absolute, left, type, translate, odd;
    u8 main_lengths[LzxMain], extra_lengths[LzxLength];
    LzxCode main, extra, low;
    u8 history[LzxMaxWindow];
} Lzx;
static int lzx_start(Lzx *s, unsigned bits) {
    if (bits < 15 || bits > 21)
        return 0;
    // Reads of history are bounded by the number of bytes produced.
    memset(s, 0, __builtin_offsetof(Lzx, history));
    s->capacity = 1u << bits;
    unsigned slots = bits < 20 ? 2 * bits : bits == 20 ? 42 : 50;
    s->symbols = 256 + 8 * slots;
    s->recent[0] = s->recent[1] = s->recent[2] = 1;
    return 1;
}
static inline unsigned lzx_get(LzxInput *in, unsigned n) {
    while (in->bits < n) {
        if (in->remaining < 2) {
            in->bad = 1;
            return 0;
        }
        in->reservoir = (in->reservoir << 16) | decode(in->data, 2);
        in->bits += 16;
        in->remaining -= 2;
        in->data += 2;
    }
    in->bits -= n;
    return (in->reservoir >> in->bits) & ((1u << n) - 1);
}
// Complete canonical prefix codes. An unused alphabet may be empty, but
// every attempt to consume a code from it will fail.
static int lzx_code(LzxCode *t, const u8 *lengths, unsigned n, int optional) {
    if (!n || n > LzxMain)
        return 0;
    memset(t, 0, sizeof *t);
    for (unsigned i = 0; i < n; ++i) {
        if (lengths[i] > 16)
            return 0;
        if (lengths[i])
            ++t->count[lengths[i]];
    }
    unsigned first = 0, total = 0;
    u16 next[17];
    for (unsigned width = 1; width <= 16; ++width) {
        first = (first + t->count[width - 1]) << 1;
        if (first + t->count[width] > (1u << width))
            return 0;
        t->first[width] = first;
        next[width] = t->offset[width] = total;
        total += t->count[width];
    }
    if (!total)
        return optional;
    if (first + t->count[16] != 65536)
        return 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned width = lengths[i];
        if (!width)
            continue;
        unsigned index = next[width]++;
        t->codes[index] = i;
        if (width <= LzxQuick) {
            unsigned base = t->first[width] + index - t->offset[width];
            unsigned copies = 1u << (LzxQuick - width);
            for (unsigned j = 0; j < copies; ++j)
                t->quick[base * copies + j] = (width << LzxQuick) | i;
        }
    }
    return 1;
}
static inline unsigned lzx_read_code(LzxInput *in, const LzxCode *t) {
    // Peek without committing another word. The last code can end in
    // the middle of the last word of a frame.
    u64 peek = in->reservoir;
    unsigned available = in->bits;
    if (available < LzxQuick) {
        unsigned next = in->remaining < 2 ? 0 : decode(in->data, 2);
        peek = (peek << 16) | next;
        available += 16;
    }
    unsigned prefix = (peek >> (available - LzxQuick)) & ((1 << LzxQuick) - 1);
    unsigned entry = t->quick[prefix];
    if (entry) {
        lzx_get(in, entry >> LzxQuick);
        return entry & ((1 << LzxQuick) - 1);
    }
    unsigned value = lzx_get(in, LzxQuick);
    for (unsigned k = LzxQuick + 1; k <= 16; ++k) {
        value = value * 2 + lzx_get(in, 1);
        unsigned delta = value - t->first[k];
        if (delta < t->count[k])
            return t->codes[t->offset[k] + delta];
    }
    in->bad = 1;
    return 0;
}
static int lzx_lengths(LzxInput *in, u8 *lengths, unsigned n) {
    LzxCode tree;
    u8 sizes[20];
    for (unsigned i = 0; i < 20; ++i)
        sizes[i] = lzx_get(in, 4);
    if (in->bad || !lzx_code(&tree, sizes, 20, 0))
        return 0;
    for (unsigned at = 0; at < n;) {
        unsigned op = lzx_read_code(in, &tree), repeat = 1, value = 0;
        if (op == 17)
            repeat = 4 + lzx_get(in, 4);
        else if (op == 18)
            repeat = 20 + lzx_get(in, 5);
        else {
            if (op == 19) {
                repeat = 4 + lzx_get(in, 1);
                op = lzx_read_code(in, &tree);
                if (op > 16)
                    return 0;
            }
            value = (lengths[at] + 17 - op) % 17;
        }
        if (in->bad || repeat > n - at)
            return 0;
        memset(lengths + at, value, repeat);
        at += repeat;
    }
    return 1;
}
static int lzx_begin_block(Lzx *s, LzxInput *in) {
    s->type = lzx_get(in, 3);
    s->left = lzx_get(in, 24);
    if (in->bad || !s->left || !s->type || s->type > LzxRaw)
        return 0;
    if (s->type == LzxRaw) {
        // A raw block advances to the next word even when already aligned.
        if (lzx_get(in, in->bits ? in->bits : 16) || in->bad || in->remaining < 12)
            return 0;
        for (unsigned i = 0; i < 3; i++) {
            unsigned d = decode(in->data + 4 * i, 4);
            if (!d || d > s->capacity - 3)
                return 0;
            s->recent[i] = d;
        }
        in->data += 12;
        in->remaining -= 12;
        s->odd = s->left & 1;
        return 1;
    }
    if (s->type == LzxAligned) {
        u8 sizes[8];
        for (unsigned i = 0; i < 8; i++)
            sizes[i] = lzx_get(in, 3);
        if (in->bad || !lzx_code(&s->low, sizes, 8, 1))
            return 0;
    }
    return lzx_lengths(in, s->main_lengths, 256) &&
           lzx_lengths(in, s->main_lengths + 256, s->symbols - 256) &&
           lzx_code(&s->main, s->main_lengths, s->symbols, 0) &&
           lzx_lengths(in, s->extra_lengths, LzxLength) &&
           lzx_code(&s->extra, s->extra_lengths, LzxLength, 1);
}
static inline unsigned lzx_distance(Lzx *s, LzxInput *in, unsigned slot) {
    if (slot < 3) {
        unsigned d = s->recent[slot];
        s->recent[slot] = s->recent[0];
        s->recent[0] = d;
        return d;
    }
    unsigned bits = slot < 36 ? (slot >> 1) - 1 : 17;
    unsigned base = slot < 36 ? (2 + (slot & 1)) << bits : (slot - 34) << 17;
    unsigned suffix;
    if (s->type == LzxAligned && bits >= 3) {
        suffix = lzx_get(in, bits - 3) << 3;
        suffix |= lzx_read_code(in, &s->low);
    } else
        suffix = lzx_get(in, bits);
    unsigned d = base + suffix - 2;
    s->recent[2] = s->recent[1];
    s->recent[1] = s->recent[0];
    s->recent[0] = d;
    return d;
}
static void lzx_translate(u8 *out, unsigned n, unsigned address, unsigned size) {
    if (!size || n <= 10 || address >= 0x40000000)
        return;
    for (unsigned i = 0; i < n - 10; ++i) {
        if (out[i] != 0xe8)
            continue;
        long pos = address + i;
        long target = (int)decode(out + i + 1, 4);
        if (target >= -pos && target < size)
            encode(out + i + 1, 4, target >= 0 ? target - pos : target + size);
        i += 4;
    }
}
static int lzx_frame(Lzx *s, const u8 *packet, unsigned bytes, u8 *out, unsigned raw, int last) {
    if (!s->capacity || !bytes || !raw || raw > LzxFrame || (!last && raw != LzxFrame) ||
        s->absolute > 0x7fffffffu - raw)
        return 0;
    LzxInput r = {.data = packet, .remaining = bytes};
    if (!s->absolute && lzx_get(&r, 1)) {
        unsigned high = lzx_get(&r, 16);
        s->translate = (high << 16) | lzx_get(&r, 16);
        if (!s->translate || s->translate > 0x7fffffffu)
            return 0;
    }
    const unsigned mask = s->capacity - 1;
    unsigned at = 0;
    // The window is a power-of-two multiple of a full frame. Keep the
    // pre-translation bytes for matches across members of one folder.
    u8 *frame = s->history + (s->absolute & mask);
    while (at < raw) {
        if (!s->left && !lzx_begin_block(s, &r))
            return 0;
        unsigned part = s->left < raw - at ? s->left : raw - at;
        if (s->type == LzxRaw) {
            if (r.remaining < part)
                return 0;
            memcpy(frame + at, r.data, part);
            r.data += part;
            r.remaining -= part;
            at += part;
            if (s->left == part && s->odd) {
                if (!r.remaining)
                    return 0;
                ++r.data;
                --r.remaining;
            }
        } else {
            unsigned limit = at + part;
            while (at < limit) {
                unsigned symbol = lzx_read_code(&r, &s->main);
                if (r.bad)
                    return 0;
                if (symbol < 256) {
                    frame[at++] = symbol;
                    continue;
                }
                unsigned length = 2 + (symbol & 7);
                if (length == 9)
                    length += lzx_read_code(&r, &s->extra);
                unsigned d = lzx_distance(s, &r, (symbol - 256) >> 3);
                if (r.bad || !d || d > s->absolute + at || d > mask - 2 || length > limit - at)
                    return 0;
                unsigned start = s->absolute + at - d;
                for (unsigned i = 0; i < length; ++i)
                    frame[at++] = s->history[(start + i) & mask];
            }
        }
        s->left -= part;
    }
    if (r.bad || r.remaining || (last && s->left) || lzx_get(&r, r.bits))
        return 0;
    memcpy(out, frame, raw);
    lzx_translate(out, raw, s->absolute, s->translate);
    s->absolute += raw;
    if (last)
        s->capacity = 0;
    return 1;
}
