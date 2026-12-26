#include "vector.h"
// Integer modified immediate encodings. The three high bits of imm8 live
// above cmode. In the .2D / D form each bit expands into an entire byte.
static int modified_immediate(u32 op, unsigned d, unsigned bytes) {
    unsigned mode = (op >> 12) & 15, invert = (op >> 29) & 1;
    unsigned imm = ((op >> 11) & 224) | ((op >> 5) & 31);
    if (mode == 15)
        return 0; // floating point
    unsigned width;
    u64 lane;
    if (mode < 12) {
        width = mode < 8 ? 4 : 2;
        lane = (u64)imm << (8 * ((mode >> 1) & 3));
    } else if (mode < 14) {
        width = 4;
        unsigned shift = mode == 12 ? 8 : 16;
        lane = (((u64)imm + 1) << shift) - 1;
    } else if (invert) {
        width = 8;
        lane = 0;
        for (unsigned i = 0; i < 8; i++)
            if (imm & (1u << i))
                lane |= 255ul << (8 * i);
    } else {
        width = 1;
        lane = imm;
    }
    if (invert && mode < 14)
        lane = ~lane;
    for (unsigned i = 0; i < bytes; i += width) {
        u64 result = lane;
        if (mode < 12 && (mode & 1)) {
            u64 previous = decode(vectors[d] + i, width);
            result = invert ? previous & lane : previous | lane;
        }
        encode(vectors[d] + i, width, result);
    }
    if (bytes == 8)
        encode(vectors[d] + 8, 8, 0);
    return 1;
}
static int neon(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned q = (op >> 30) & 1, bytes = q ? 16 : 8;
    u32 reverse = op & 0xbf3ffc00u;
    if (reverse == 0x0e200800 || reverse == 0x2e200800 || reverse == 0x0e201800) {
        unsigned group = reverse == 0x0e200800 ? 8 : reverse == 0x2e200800 ? 4 : 2;
        unsigned width = 1u << ((op >> 22) & 3);
        if (width >= group)
            fail("reserved REV element size", op);
        // Reverse lanes within each block without reversing bytes in a lane.
        u8 result[16] = {0};
        for (unsigned i = 0; i < bytes; i++)
            result[i] = vectors[n][i ^ (group - width)];
        move_vector(vectors[d], result, 16);
        return 1;
    }
    if ((op & 0x9ff80c00u) == 0x0f000400)
        return modified_immediate(op, d, bytes);
    if ((op & 0x9fc0fc00u) == 0x0f00a400u) { // SSHLL, USHLL and upper-source forms
        unsigned imm = (op >> 16) & 63;
        if (imm < 8)
            fail("reserved shift-long width", op);
        unsigned width = imm >= 32 ? 4 : imm >= 16 ? 2 : 1;
        unsigned shift = imm - width * 8;
        u8 result[16];
        for (unsigned i = 0; i < 8; i += width) {
            u64 lane = decode(vectors[n] + 8 * q + i, width);
            if (!(op & (1u << 29)))
                lane = sext(lane, 8 * width);
            encode(result + 2 * i, 2 * width, lane << shift);
        }
        move_vector(vectors[d], result, 16);
        return 1;
    }
    if ((op & 0xbf3ffc00u) == 0x0e212800u) { // XTN clears the top half, XTN2 preserves the bottom.
        unsigned width = 1u << ((op >> 22) & 3);
        if (width > 4)
            fail("reserved narrowing width", op);
        u8 result[8];
        for (unsigned i = 0; i < 8; i += width)
            encode(result + i, width, decode(vectors[n] + 2 * i, width));
        move_vector(vectors[d] + 8 * q, result, 8);
        if (!q)
            encode(vectors[d] + 8, 8, 0);
        return 1;
    }
    if ((op & 0xbfe08400u) == 0x2e000000) { // EXT (byte offset in N:M)
        unsigned start = (op >> 11) & 15;
        if (start >= bytes)
            fail("reserved EXT offset", op);
        u8 result[16] = {0};
        for (unsigned i = 0; i < bytes; i++) {
            unsigned index = start + i;
            result[i] = index < bytes ? vectors[n][index] : vectors[m][index - bytes];
        }
        move_vector(vectors[d], result, 16);
        return 1;
    }
    int unscaled = (op & 0x3f200c00) == 0x3c000000;
    if (unscaled || (op & 0x3f000000) == 0x3d000000) {
        unsigned width = 1u << (op >> 30);
        if (n == 31 && (reg[n] & 15))
            fail("unaligned A64 SP", reg[n]);
        if (op & (1u << 23)) {
            if (width != 1)
                fail("reserved SIMD transfer", op);
            width = 16;
        }
        u64 addr = reg[n] + (unscaled ? sext(op >> 12, 9) : width * ((op >> 10) & 4095u));
        int reading = !!(op & (1u << 22));
        u8 *p = cpu_access(addr, width, reading ? R : W);
        if (!p)
            return 1;
        if (reading) {
            move_vector(vectors[d], p, width);
            for (unsigned j = width; j < 16; j++)
                vectors[d][j] = 0;
        } else
            move_vector(p, vectors[d], width);
        return 1;
    }
    if ((op & 0xbffffc00u) == 0x2e205800u) { // MVN (NOT)
        for (unsigned i = 0; i < 16; i++)
            vectors[d][i] = i < bytes ? (u8)~vectors[n][i] : 0;
        return 1;
    }
    int sum = (op & 0xbf3ffc00u) == 0x0e31b800u;
    if (sum || (op & 0x9f3efc00u) == 0x0e30a800u) { // ADDV, [SU]M{IN,AX}V
        unsigned width = 1u << ((op >> 22) & 3);
        if (width == 8 || (width == 4 && !q))
            fail("reserved SIMD reduction width", op);
        int minimum = (op >> 16) & 1;
        u64 sign = (op & (1u << 29)) ? 0 : 1ul << (width * 8 - 1);
        u64 result = decode(vectors[n], width);
        for (unsigned i = width; i < bytes; i += width) {
            u64 x = decode(vectors[n] + i, width);
            if (sum)
                result += x;
            else if (((x ^ sign) < (result ^ sign)) == minimum)
                result = x;
        }
        encode(vectors[d], 8, result & mask(width));
        encode(vectors[d] + 8, 8, 0);
        return 1;
    }
    int equal = (op & 0xbf20fc00u) == 0x2e208c00u;
    if (equal || (op & 0xbf20fc00) == 0x0e208400 || (op & 0xbf20fc00) == 0x2e208400) {
        unsigned width = 1u << ((op >> 22) & 3);
        if (width == 8 && !q)
            fail("reserved SIMD width", op);
        lanes(vectors[d], vectors[n], vectors[m], width, bytes,
              equal               ? VectorEqual
              : (op & (1u << 29)) ? VectorSub
                                  : VectorAdd);
        return 1;
    }
    if ((op & 0xbfe0fc00) == 0x0e003c00) { // UMOV
        if (!m || (m & 15) == 0)
            fail("invalid UMOV index", op);
        unsigned width = 1u << __builtin_ctz(m);
        if ((width == 8) != q)
            fail("invalid UMOV width", op);
        if (d != 31)
            reg[d] = decode(vectors[n] + (m >> 1 & ~(width - 1)), width);
        return 1;
    }
    switch (op & 0xbfe0fc00) {
    case 0x0e201c00:
        lanes(vectors[d], vectors[n], vectors[m], 1, bytes, VectorAnd);
        return 1;
    case 0x0e601c00:
        lanes(vectors[d], vectors[m], vectors[n], 1, bytes, VectorAndNot);
        return 1;
    case 0x0ea01c00:
        lanes(vectors[d], vectors[n], vectors[m], 1, bytes, VectorOr);
        return 1;
    case 0x2e201c00:
        lanes(vectors[d], vectors[n], vectors[m], 1, bytes, VectorXor);
        return 1;
    }
    return 0;
}
