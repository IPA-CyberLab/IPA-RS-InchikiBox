// SQXTN, UQXTN and SQXTUN (scalar, vector, high half). Clamp at
// the original width, including values that have bit 63 set. FPSR.QC
// accumulates across lanes and instructions until the guest writes FPSR.
static int neon_saturating_narrow(u32 op, unsigned d, unsigned n) {
    int scalar = !!(op & (1u << 28));
    u32 kind = op & (scalar ? 0xff3ffc00u : 0xbf3ffc00u);
    if (scalar) {
        if (kind != 0x5e214800 && kind != 0x7e214800 && kind != 0x7e212800)
            return 0;
    } else if (kind != 0x0e214800 && kind != 0x2e214800 && kind != 0x2e212800)
        return 0;
    unsigned width = 1u << ((op >> 22) & 3);
    if (width > 4)
        fail("reserved ARM64 saturating narrow width", op);
    unsigned bottom = (!scalar && (op & (1u << 30))) ? 8 : 0;
    int out_unsigned = !!(op & (1u << 29));
    int in_unsigned = out_unsigned && (op & 0x4000);
    long bound = 1l << (width * 8 - !out_unsigned);
    long low = out_unsigned ? 0 : -bound, high = bound - 1;
    u8 out[16] = {0};
    if (bottom)
        move_vector(out, vectors[d], 8);
    for (unsigned i = 0; i < (scalar ? width : 8); i += width) {
        u64 raw = decode(vectors[n] + 2 * i, 2 * width);
        // UQXTN must compare the raw source before any host signed cast.
        long value;
        if (in_unsigned && raw > (u64)high) {
            value = high;
            fpu.fpsr |= 1u << 27;
        } else {
            value = in_unsigned ? (long)raw : (long)sext(raw, 16 * width);
            if (value < low || value > high) {
                value = value < low ? low : high;
                fpu.fpsr |= 1u << 27;
            }
        }
        encode(out + bottom + i, width, value);
    }
    move_vector(vectors[d], out, 16);
    return 1;
}
// [SU][Q][R]SHL, register form. A negative signed low byte shifts
// right. Rounding uses the last lost bit, including at the lane width.
static int neon_shift_register(u32 op, unsigned d, unsigned n, unsigned m, unsigned bytes) {
    if ((op & 0x8f20e400u) != 0x0e204400u)
        return 0;
    unsigned width = 1u << ((op >> 22) & 3), bits = width * 8;
    int scalar = !!(op & (1u << 28)), unsign = !!(op & (1u << 29));
    int sat = !!(op & 0x800), rounding = !!(op & 0x1000);
    if ((scalar && (bytes != 16 || (!sat && width != 8))) ||
        (!scalar && width == 8 && bytes == 8))
        fail("reserved ARM64 register shift shape", op);
    u64 top = 1ul << (bits - 1), limit = mask(width);
    u8 out[16] = {0};
    for (unsigned i = 0; i < (scalar ? width : bytes); i += width) {
        u64 x = decode(vectors[n] + i, width);
        unsigned amount = vectors[m][i];
        u64 value;
        if (amount >= 128) {
            unsigned right = 256 - amount;
            value = lane_right(x, width, right, !unsign);
            if (rounding) {
                if (right > bits)
                    value = 0;
                else
                    value += (x >> (right - 1)) & 1;
            }
        } else {
            value = amount < bits ? (x << amount) & limit : 0;
            if (sat && x && (amount >= bits ||
                             (lane_right(value, width, amount, !unsign) & limit) != x)) {
                value = unsign ? limit : x & top ? top : top - 1;
                fpu.fpsr |= 1u << 27;
            }
        }
        encode(out + i, width, value);
    }
    move_vector(vectors[d], out, 16);
    return 1;
}
// Integer three-same vector encodings. Decode only allocated operations;
// the size field also selects unrelated instructions in other groups.
static int neon_packed(u32 op, unsigned d, unsigned n, unsigned m, unsigned bytes) {
    unsigned operation, width = 1u << (op >> 22 & 3);
    int unsign = (op >> 29) & 1;
    switch (op & 0x9f20fc00u) {
    case 0x0e200400:
        operation = LaneHalf;
        break;
    case 0x0e200c00:
        operation = LaneAddSat;
        break;
    case 0x0e201400:
        operation = LaneRoundedHalf;
        break;
    case 0x0e202400:
        operation = LaneHalfSub;
        break;
    case 0x0e202c00:
        operation = LaneSubSat;
        break;
    case 0x0e203400:
        operation = LaneGreater;
        break;
    case 0x0e203c00:
        operation = LaneAtLeast;
        break;
    case 0x0e206400:
        operation = LaneMax;
        break;
    case 0x0e206c00:
        operation = LaneMin;
        break;
    case 0x0e207400:
        operation = LaneDifference;
        break;
    case 0x0e207c00:
        operation = LaneAccDifference;
        break;
    case 0x0e209400:
        operation = unsign ? LaneSubProduct : LaneAccProduct;
        break;
    case 0x0e209c00:
        if (unsign)
            return 0;
        operation = LaneMultiply;
        break;
    default:
        return 0;
    }
    if (width == 8 && (bytes == 8 || (operation != LaneAddSat && operation != LaneSubSat &&
                                      operation != LaneGreater && operation != LaneAtLeast)))
        fail("reserved ARM64 packed element size", op);
    if (packed_lanes(vectors[d], vectors[n], vectors[m], width, bytes, operation, unsign))
        fpu.fpsr |= 1u << 27;
    return 1;
}
// TBL/TBX use full 16-byte table registers even for 8-byte results. A
// register list can wrap from v31 to v0. The destination may be a table,
// the index vector or both.
static int neon_permute(u32 op, unsigned d, unsigned n, unsigned m, unsigned bytes) {
    u8 out[16] = {0};
    if ((op & 0xbfe08c00u) == 0x0e000000u) {
        unsigned count = 1 + ((op >> 13) & 3);
        int extend = op & (1u << 12);
        for (unsigned i = 0; i < bytes; i++) {
            unsigned index = vectors[m][i];
            if (index < 16 * count)
                out[i] = vectors[(n + index / 16) & 31][index % 16];
            else if (extend)
                out[i] = vectors[d][i];
        }
    } else if ((op & 0xbf208c00u) == 0x0e000800u) {
        unsigned width = 1u << (op >> 22 & 3), kind = (op >> 12) & 3, half = (op >> 14) & 1;
        if (!kind || width >= bytes)
            fail("reserved ARM64 permutation", op);
        unsigned split = bytes / (2 * width);
        for (unsigned i = 0; i < 2 * split; i++) {
            unsigned regid = (i & 1) ? m : n, lane;
            if (kind == 1) { // UZP
                regid = i < split ? n : m;
                lane = 2 * (i % split) + half;
            } else if (kind == 2) // TRN
                lane = (i & ~1u) + half;
            else // ZIP
                lane = i / 2 + half * split;
            move_vector(out + i * width, vectors[regid] + lane * width, width);
        }
    } else
        return 0;
    move_vector(vectors[d], out, 16);
    return 1;
}
// Widening products and absolute differences. Q selects the upper half
// of each input. In the accumulating variants d is always a full vector.
static int neon_product(u32 op, unsigned d, unsigned n, unsigned m) {
    u32 key = op & 0x9f20fc00u;
    int diff = key == 0x0e205000 || key == 0x0e207000;
    if (!diff && key != 0x0e208000 && key != 0x0e20a000 && key != 0x0e20c000)
        return 0;
    unsigned width = 1u << (op >> 22 & 3), base = (op >> 30 & 1) * 8;
    if (width == 8)
        fail("reserved ARM64 long product size", op);
    u8 out[16];
    for (unsigned i = 0; i < 8; i += width) {
        u64 x = decode(vectors[n] + base + i, width), y = decode(vectors[m] + base + i, width);
        if (!(op & (1u << 29))) {
            x = sext(x, 8 * width);
            y = sext(y, 8 * width);
        }
        u64 v = diff ? ((long)x < (long)y ? y - x : x - y) : x * y;
        if (key != 0x0e20c000 && key != 0x0e207000) {
            u64 acc = decode(vectors[d] + 2 * i, 2 * width);
            v = key == 0x0e20a000 ? acc - v : acc + v;
        }
        encode(out + 2 * i, 2 * width, v);
    }
    move_vector(vectors[d], out, 16);
    return 1;
}
// SHL/SLI, SRI, [SU][R]SHR and [SU][R]SRA with an immediate count.
static int neon_shift(u32 op, unsigned d, unsigned n, unsigned bytes) {
    if ((op & 0x9f800c00u) != 0x0f000400u)
        return 0;
    unsigned kind = op >> 12 & 15, imm = op >> 16 & 127;
    int unsign = (op >> 29) & 1;
    // immh == 0 belongs to the modified-immediate instruction group.
    if (imm < 8 || kind > 5 || (kind == 4 && !unsign))
        return 0;
    unsigned width = imm >= 64 ? 8 : imm >= 32 ? 4 : imm >= 16 ? 2 : 1;
    if (width == 8 && bytes == 8)
        fail("reserved ARM64 shift width", op);
    for (unsigned i = 0; i < bytes; i += width) {
        u64 x = decode(vectors[n] + i, width), old = decode(vectors[d] + i, width), value;
        if (kind == 5) {
            unsigned shift = imm - 8 * width;
            value = x << shift;
            if (unsign)
                value |= old & ((1ul << shift) - 1);
        } else {
            unsigned shift = 16 * width - imm;
            value = lane_right(x, width, shift, !unsign);
            if (kind == 4)
                value |= old & ~lane_right(mask(width), width, shift, 0);
            // Round from the last shifted-out bit. Adding a bias before
            // the shift would discard the carry at width 64.
            if (kind & 2)
                value += (x >> (shift - 1)) & 1;
            if (kind & 1)
                value += old;
        }
        encode(vectors[d] + i, width, value);
    }
    if (bytes == 8)
        encode(vectors[d] + 8, 8, 0);
    return 1;
}
// [R]ADDHN, [R]SUBHN, [R]SHRN, including the upper-destination forms.
// Only the low result lane matters after shifting, so wrapping the sum at
// 64 bits is valid for both signed and unsigned inputs.
static int neon_high(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned width, shift;
    int round, subtract = !!(op & (1u << 13));
    int immediate = (op & 0xbf80f400u) == 0x0f008400u;
    if (immediate) {
        unsigned imm = op >> 16 & 127;
        if (imm < 8)
            return 0;
        if (imm >= 64)
            fail("reserved ARM64 narrow shift", op);
        width = imm >= 32 ? 4 : imm >= 16 ? 2 : 1;
        shift = 16 * width - imm;
        round = !!(op & (1u << 11));
    } else if ((op & 0x9f20dc00u) == 0x0e204000u) {
        width = 1u << (op >> 22 & 3);
        if (width == 8)
            fail("reserved ARM64 narrow sum", op);
        shift = 8 * width;
        round = !!(op & (1u << 29));
    } else
        return 0;
    unsigned upper = (op >> 30 & 1);
    u8 out[8];
    for (unsigned i = 0; i < 8; i += width) {
        u64 x = decode(vectors[n] + 2 * i, 2 * width);
        if (!immediate) {
            u64 y = decode(vectors[m] + 2 * i, 2 * width);
            x = subtract ? x - y : x + y;
        }
        if (round)
            x += 1ul << (shift - 1);
        encode(out + i, width, x >> shift);
    }
    move_vector(vectors[d] + 8 * upper, out, 8);
    if (!upper)
        encode(vectors[d] + 8, 8, 0);
    return 1;
}
