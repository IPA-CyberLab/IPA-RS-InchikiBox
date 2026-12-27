// The two inputs contribute one half of the destination each, unlike
// ordinary three-register arithmetic. Stage the result for all aliases.
static int neon_pairwise(u32 op, unsigned d, unsigned n, unsigned m, unsigned bytes) {
    u8 out[16] = {0};
    unsigned width = 1u << ((op >> 22) & 3);
    int unsign = (op >> 29) & 1;
    u32 kind = op & 0x9f20fc00u;
    if ((op & 0xfffffc00u) == 0x5ef1b800u) { // ADDP Dd, Vn.2D
        encode(out, 8, decode(vectors[n], 8) + decode(vectors[n] + 8, 8));
    } else if ((op & 0xbf20fc00u) == 0x0e20bc00u || kind == 0x0e20a400u || kind == 0x0e20ac00u) {
        int add = kind == 0x0e20bc00u;
        if (width >= bytes || (!add && width == 8))
            fail("reserved ARM64 pairwise width", op);
        u64 sign = unsign ? 0 : 1ul << (width * 8 - 1);
        for (unsigned i = 0; i < bytes; i += width) {
            unsigned half = bytes / 2;
            const u8 *pair = vectors[i < half ? n : m] + 2 * (i % half);
            u64 a = decode(pair, width), b = decode(pair + width, width);
            int smaller = (a ^ sign) < (b ^ sign);
            u64 value = add ? a + b : smaller == (kind == 0x0e20ac00u) ? a : b;
            encode(out + i, width, value);
        }
    } else if ((op & 0x9f3fbc00u) == 0x0e202800u) { // [SU]ADDLP, [SU]ADALP
        if (width == 8)
            fail("reserved ARM64 widening pair", op);
        for (unsigned i = 0; i < bytes; i += 2 * width) {
            u64 a = decode(vectors[n] + i, width), b = decode(vectors[n] + i + width, width);
            if (!unsign) {
                a = sext(a, width * 8);
                b = sext(b, width * 8);
            }
            u64 old = (op & 0x4000) ? decode(vectors[d] + i, 2 * width) : 0;
            encode(out + i, 2 * width, old + a + b);
        }
    } else
        return 0;
    move_vector(vectors[d], out, 16);
    return 1;
}

// SQDMULH and SQRDMULH. Keep the product undoubled to avoid signed
// overflow even for -2^31 * -2^31. Only that positive endpoint saturates.
static int neon_double_high(u32 op, unsigned d, unsigned n, unsigned m, unsigned bytes) {
    if ((op & 0x9f20fc00u) != 0x0e20b400u)
        return 0;
    unsigned width = 1u << ((op >> 22) & 3);
    if (width != 2 && width != 4)
        fail("reserved ARM64 high product", op);
    unsigned bits = width * 8;
    u64 sign = 1ul << (bits - 1);
    u64 round = (op & (1u << 29)) ? sign / 2 : 0;
    for (unsigned i = 0; i < bytes; i += width) {
        u64 x = decode(vectors[n] + i, width), y = decode(vectors[m] + i, width);
        u64 high;
        if (x == sign && y == sign) {
            high = sign - 1;
            fpu.fpsr |= 1u << 27;
        } else {
            u64 product = sext(x, bits) * sext(y, bits);
            high = (product + round) >> (bits - 1);
        }
        encode(vectors[d] + i, width, high);
    }
    if (bytes == 8)
        encode(vectors[d] + 8, 8, 0);
    return 1;
}

static int neon_signed_unary(u32 op, unsigned d, unsigned n, unsigned bytes) {
    u32 kind = op & 0x9f3ffc00u;
    int u = (op >> 29) & 1;
    if (kind != 0x0e207800u && kind != 0x0e208800u && kind != 0x0e209800u &&
        (kind != 0x0e20a800u || u) && kind != 0x0e20b800u)
        return 0;
    unsigned width = 1u << ((op >> 22) & 3);
    if (width == 8 && bytes == 8)
        fail("reserved ARM64 unary vector", op);
    u64 sign = 1ul << (width * 8 - 1);
    for (unsigned i = 0; i < bytes; i += width) {
        u64 x = decode(vectors[n] + i, width), result;
        int negative = !!(x & sign);
        if (kind == 0x0e207800u || kind == 0x0e20b800u) { // [SQ]ABS and [SQ]NEG
            if (kind == 0x0e207800u && x == sign) {
                result = sign - 1;
                fpu.fpsr |= 1u << 27;
            } else
                result = u || negative ? 0 - x : x;
        } else {
            int match;
            if (kind == 0x0e208800u) // CMGT, CMGE
                match = !negative && (u || x);
            else if (kind == 0x0e209800u) // CMEQ, CMLE
                match = !x || (u && negative);
            else // CMLT
                match = negative;
            result = match ? ~0ul : 0;
        }
        encode(vectors[d] + i, width, result);
    }
    if (bytes == 8)
        encode(vectors[d] + 8, 8, 0);
    return 1;
}
