// Legacy PCMP{E,I}STR{I,M}. Both explicit lengths are signed and
// saturate after taking the magnitude, including INT_MIN.
static unsigned sse_string_length(u64 value, int wide, unsigned count) {
    unsigned w = wide ? 8 : 4;
    value &= mask(w);
    if (value >> (8 * w - 1))
        value = (-value) & mask(w);
    return value < count ? (unsigned)value : count;
}
static unsigned sse_string_elements(u16 out[16], const u8 *src, unsigned width, int implicit,
                                    int sign) {
    unsigned count = 16 / width;
    unsigned bias = sign ? 1u << (8 * width - 1) : 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned raw = decode(src + width * i, width);
        if (implicit && !raw)
            return i;
        out[i] = raw ^ bias;
    }
    return count;
}
static void sse_string_compare(const u8 *left, const u8 *right, unsigned op, unsigned control,
                               unsigned rex) {
    unsigned width = (control & 1) + 1, count = 16 / width;
    u16 a[16], b[16];
    unsigned na = sse_string_elements(a, left, width, op & 2, control & 2);
    unsigned nb = sse_string_elements(b, right, width, op & 2, control & 2);
    if (!(op & 2)) {
        na = sse_string_length(reg[0], rex & 8, count);
        nb = sse_string_length(reg[2], rex & 8, count);
    }
    unsigned bits = 0;
    for (unsigned i = 0; i < count; i++) {
        int match = 0;
        switch ((control >> 2) & 3) {
        case 0: // any
            if (i < nb)
                for (unsigned j = 0; j < na; j++)
                    if (a[j] == b[i]) {
                        match = 1;
                        break;
                    }
            break;
        case 1: // ranges must have both endpoints
            if (i < nb)
                for (unsigned j = 1; j < na; j += 2)
                    if (a[j - 1] <= b[i] && b[i] <= a[j]) {
                        match = 1;
                        break;
                    }
            break;
        case 2: // equal each, including two invalid positions
            match = i >= na ? i >= nb : i < nb && a[i] == b[i];
            break;
        case 3:
            // Equal ordered compares only positions in this vector. An
            // invalid right position inside the vector ends a valid match.
            match = 1;
            for (unsigned j = 0; j < na && i + j < count; j++)
                if (i + j >= nb || a[j] != b[i + j]) {
                    match = 0;
                    break;
                }
            break;
        }
        bits |= (unsigned)match << i;
    }
    if (control & 16)
        bits ^= (1u << ((control & 32) ? nb : count)) - 1;
    carry = bits != 0;
    zero = nb < count;
    negative = na < count;
    overflow = bits & 1;
    auxiliary = parity = 0;
    if (op & 1) {
        unsigned index = count;
        if (bits)
            index = (control & 64) ? 31 - __builtin_clz(bits) : __builtin_ctz(bits);
        reg[1] = index;
    } else if (control & 64) {
        for (unsigned i = 0; i < count; i++)
            encode(vectors[0] + width * i, width, -(u64)((bits >> i) & 1));
    } else {
        encode(vectors[0], 8, bits);
        encode(vectors[0] + 8, 8, 0);
    }
}
