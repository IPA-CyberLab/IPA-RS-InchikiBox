#include "vector.h"
#include "neonint.h"
#include "neonpairs.h"
// A four-register LD/ST may access 64 bytes. Validate the full range
// before the first store. Shared mappings still grant at most 32 bytes
// at a time, with no atomicity promised between fragments.
static int structure_bytes(u8 *data, u64 addr, unsigned length, int mode) {
    if (!length || length > 64)
        fail("A64 structure length", length);
    int shared = addr - VIEW_BASE < VIEW_SPAN && view_access;
    if (shared && !permitted_view(addr, length, mode)) {
        address_fault("mapped view access", addr, mode, 1);
        return 0;
    }
    while (length) {
        unsigned n = shared && length > ViewTransfer ? ViewTransfer : length;
        u8 *p = resolve_address(addr, n, mode, 1);
        if (!p)
            return 0;
        if (mode == R)
            move_vector(data, p, n);
        else
            move_vector(p, data, n);
        length -= n;
        if (length) {
            view_end();
            addr += n;
            data += n;
        }
    }
    return 1;
}
// LD1..4 / ST1..4 (single structure) and LD1R..4R. Q:S:size
// selects a byte offset in each vector for a lane access. Q instead
// sets the vector length when replicating across all lanes.
static void neon_single(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned q = (op >> 30) & 1, s = (op >> 12) & 1, size = (op >> 10) & 3;
    unsigned scale = (op >> 14) & 3, count = 1 + ((op >> 21) & 1) + ((op >> 12) & 2);
    int post = op & (1u << 23), read = op & (1u << 22), replicate = scale == 3;
    unsigned offset = 8 * q + 4 * s + size;
    if ((!post && m) || (scale == 1 && (size & 1)) || (scale == 2 && ((size & 2) || (size && s))) ||
        (replicate && (!read || s)))
        fail("reserved A64 single structure", op);
    if (replicate)
        scale = size;
    else if (scale == 2 && size == 1) {
        scale = 3;
        offset = 8 * q;
    }
    if (n == 31 && (reg[n] & 15))
        fail("unaligned A64 SP", reg[n]);
    unsigned width = 1u << scale, total = count * width;
    u8 data[32];
    if (read && !structure_bytes(data, reg[n], total, R))
        return;
    for (unsigned i = 0; i < count; i++) {
        u8 *v = vectors[(d + i) & 31], *element = data + i * width;
        if (replicate) {
            for (unsigned j = 0; j < (q ? 16u : 8u); j += width)
                move_vector(v + j, element, width);
            if (!q)
                encode(v + 8, 8, 0);
        } else if (read)
            move_vector(v + offset, element, width);
        else
            move_vector(element, v + offset, width);
    }
    if (!read && !structure_bytes(data, reg[n], total, W))
        return;
    if (post)
        reg[n] += m == 31 ? total : reg[m];
}
static void neon_structures(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned kind = (op >> 12) & 15, width = 1u << ((op >> 10) & 3);
    unsigned bytes = op & (1u << 30) ? 16 : 8;
    int post = op & (1u << 23), read = op & (1u << 22);
    int interleaved = kind == 8 || kind == 4 || kind == 0;
    static const u8 counts[16] = {4, 0, 4, 0, 3, 0, 3, 1, 2, 0, 2};
    unsigned count = counts[kind], total = bytes * count;
    if (!count || (!post && m) || (interleaved && width == bytes))
        fail("reserved A64 multiple structure", op);
    if (n == 31 && (reg[n] & 15))
        fail("unaligned A64 SP", reg[n]);
    u8 data[64];
    if (read && !structure_bytes(data, reg[n], total, R))
        return;
    for (unsigned i = 0; i < count; i++) {
        u8 *v = vectors[(d + i) & 31];
        for (unsigned j = 0; j < bytes; j += width) {
            unsigned index = interleaved ? j * count + i * width : bytes * i + j;
            if (read)
                move_vector(v + j, data + index, width);
            else
                move_vector(data + index, v + j, width);
        }
        if (read && bytes == 8)
            encode(v + 8, 8, 0);
    }
    if (!read && !structure_bytes(data, reg[n], total, W))
        return;
    if (post)
        reg[n] += m == 31 ? total : reg[m];
}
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
// Insert and duplicate a lane. The low set bit in imm5 gives the element
// size in bytes. Decode the source before writing an overlapping vector.
static int neon_lane(u32 op, unsigned d, unsigned n, unsigned imm5, unsigned bytes) {
    u32 kind = op & 0xffe0fc00u;
    int general = kind == 0x4e001c00;
    int element = (op & 0xffe08400u) == 0x6e000400;
    int dup_general = (op & 0xbfe0fc00u) == 0x0e000c00;
    int dup_element = (op & 0xbfe0fc00u) == 0x0e000400;
    if (!general && !element && !dup_general && !dup_element)
        return 0;
    if (!(imm5 & 15))
        fail("reserved A64 element width", op);
    unsigned width = 1u << __builtin_ctz(imm5);
    unsigned offset = imm5 >> 1 & ~(width - 1);
    if (general || element) {
        unsigned source = (op >> 11) & 15;
        u64 value = general ? zr(n) : decode(vectors[n] + (source & ~(width - 1)), width);
        encode(vectors[d] + offset, width, value);
    } else {
        if (bytes == 8 && width == 8)
            fail("reserved A64 duplicate width", op);
        u64 value = dup_general ? zr(n) : decode(vectors[n] + offset, width);
        for (unsigned i = 0; i < bytes; i += width)
            encode(vectors[d] + i, width, value);
        if (bytes == 8)
            encode(vectors[d] + 8, 8, 0);
    }
    return 1;
}
// S/U ADDL, ADDW, SUBL, SUBW and their upper-source forms. ADDW/SUBW
// already have a wide first operand. Q selects a half of narrow inputs.
static void neon_widen(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned size = 1u << ((op >> 22) & 3);
    if (size == 8)
        fail("reserved A64 widening width", op);
    unsigned half = (op >> 30 & 1) * 8;
    int wide = op & (1u << 12), subtract = op & (1u << 13), sign = !(op & (1u << 29));
    u8 result[16];
    for (unsigned i = 0; i < 8; i += size) {
        u64 x = wide ? decode(vectors[n] + 2 * i, 2 * size) : decode(vectors[n] + half + i, size);
        u64 y = decode(vectors[m] + half + i, size);
        if (sign) {
            if (!wide)
                x = sext(x, 8 * size);
            y = sext(y, 8 * size);
        }
        encode(result + 2 * i, 2 * size, subtract ? x - y : x + y);
    }
    move_vector(vectors[d], result, 16);
}
static int neon(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned q = (op >> 30) & 1, bytes = q ? 16 : 8;
    if (neon_high(op, d, n, m) || neon_shift(op, d, n, bytes) ||
        neon_shift_register(op, d, n, m, bytes) || neon_packed(op, d, n, m, bytes) ||
        neon_product(op, d, n, m) || neon_permute(op, d, n, m, bytes) ||
        neon_lane(op, d, n, m, bytes) || neon_pairwise(op, d, n, m, bytes) ||
        neon_signed_unary(op, d, n, bytes) || neon_double_high(op, d, n, m, bytes) ||
        neon_saturating_narrow(op, d, n))
        return 1;
    if ((op & 0xbffffc00u) == 0x0e205800u) { // CNT
        for (unsigned i = 0; i < 16; i++)
            vectors[d][i] = i < bytes ? __builtin_popcount(vectors[n][i]) : 0;
        return 1;
    }
    if ((op & 0x9f3ffc00u) == 0x0e303800u) { // SADDLV, UADDLV
        unsigned width = 1u << ((op >> 22) & 3);
        if (width == 8 || (width == 4 && !q))
            fail("reserved SIMD widening reduction width", op);
        u64 result = 0;
        for (unsigned i = 0; i < bytes; i += width) {
            u64 x = decode(vectors[n] + i, width);
            result += op & (1u << 29) ? x : sext(x, 8 * width);
        }
        encode(vectors[d], 8, result & mask(2 * width));
        encode(vectors[d] + 8, 8, 0);
        return 1;
    }
    if ((op & 0x9f20cc00u) == 0x0e200000u) {
        neon_widen(op, d, n, m);
        return 1;
    }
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
    int indexed = (op & 0x3f200000) == 0x3c000000;
    int register_offset = (op & 0x3f204c00) == 0x3c204800;
    if (indexed || register_offset || (op & 0x3f000000) == 0x3d000000) {
        unsigned width = 1u << (op >> 30);
        if (n == 31 && (reg[n] & 15))
            fail("unaligned A64 SP", reg[n]);
        if (op & (1u << 23)) {
            if (width != 1)
                fail("reserved SIMD transfer", op);
            width = 16;
        }
        u64 addr = reg[n], next = 0;
        unsigned writeback = 0;
        if (register_offset) {
            // UXTW, LSL, SXTW and SXTX, optionally scaled by the
            // transfer size. XZR, not SP, is the zero offset register.
            u64 index = zr(m);
            if (!(op & 0x2000))
                index = op & 0x8000 ? sext(index, 32) : (u32)index;
            addr += index * ((op & 0x1000) ? width : 1);
        } else if (indexed) {
            unsigned mode = op >> 10 & 3;
            if (mode == 2)
                fail("reserved SIMD address mode", op);
            next = addr + sext(op >> 12, 9);
            writeback = mode & 1;
            if (mode != 1)
                addr = next;
        } else
            addr += width * ((op >> 10) & 4095u);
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
        if (writeback)
            reg[n] = next;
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
    int scalar = (op & 0xdfe0fc00u) == 0x5ee08c00u;
    int compare = scalar || (op & 0x9f20fc00u) == 0x0e208c00u;
    if (compare || (op & 0x9f20fc00u) == 0x0e208400u) {
        unsigned width = 1u << ((op >> 22) & 3);
        if (width == 8 && !q)
            fail("reserved SIMD width", op);
        int u = (op >> 29) & 1;
        unsigned kind = compare ? (u ? VectorEqual : VectorTest) : (u ? VectorSub : VectorAdd);
        lanes(vectors[d], vectors[n], vectors[m], width, scalar ? 8 : bytes, kind);
        return 1;
    }
    if ((op & 0xbfe0ec00) == 0x0e002c00) { // SMOV, UMOV
        int sign = !(op & 0x1000);
        if (!(m & 15))
            fail("invalid A64 element index", op);
        unsigned width = 1u << __builtin_ctz(m);
        if (sign ? (width >= (q ? 8u : 4u)) : ((width == 8) != q))
            fail("invalid A64 element move width", op);
        u64 value = decode(vectors[n] + ((m >> 1) & ~(width - 1)), width);
        if (sign)
            value = sext(value, width * 8);
        if (d != 31)
            reg[d] = q ? value : (u32)value;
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
    case 0x2e601c00:   // BSL
    case 0x2ea01c00:   // BIT
    case 0x2ee01c00:   // BIF
    case 0x0ee01c00: { // ORN
        // D can be a source, a mask, or either explicit operand.
        // Read all three lane values before replacing any of them.
        for (unsigned i = 0; i < bytes; i += 8) {
            u64 old = decode(vectors[d] + i, 8), x = decode(vectors[n] + i, 8),
                y = decode(vectors[m] + i, 8);
            u64 result;
            if (!(op & (1u << 29)))
                result = x | ~y;
            else if (!(op & (1u << 23)))
                result = (old & x) | (~old & y);
            else if (op & (1u << 22))
                result = (y & old) | (~y & x);
            else
                result = (y & x) | (~y & old);
            encode(vectors[d] + i, 8, result);
        }
        if (!q)
            encode(vectors[d] + 8, 8, 0);
        return 1;
    }
    case 0x2e201c00:
        lanes(vectors[d], vectors[n], vectors[m], 1, bytes, VectorXor);
        return 1;
    }
    return 0;
}
