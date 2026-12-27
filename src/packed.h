// Per-lane operations shared by legacy SSE2 and Advanced SIMD. All source
// lanes, including the accumulator, are read before writing the same lane.
// Saturation is reported to the ISA layer (sticky FPSR.QC only on Arm).
enum {
    LaneMin = 1,
    LaneMax,
    LaneGreater,
    LaneAtLeast,
    LaneAddSat,
    LaneSubSat,
    LaneHalf,
    LaneRoundedHalf,
    LaneHalfSub,
    LaneDifference,
    LaneAccDifference,
    LaneMultiply,
    LaneAccProduct,
    LaneSubProduct
};
static int packed_lanes(u8 *dst, const u8 *a, const u8 *b, unsigned width, unsigned bytes,
                        unsigned operation, int unsign) {
    unsigned bits = 8 * width;
    u64 max = mask(width), sign = 1ul << (bits - 1), bias = unsign ? 0 : sign;
    int saturated = 0;
    for (unsigned i = 0; i < bytes; i += width) {
        u64 x = decode(a + i, width), y = decode(b + i, width);
        u64 v;
        int less = (x ^ bias) < (y ^ bias);
        switch (operation) {
        case LaneMin:
            v = less ? x : y;
            break;
        case LaneMax:
            v = less ? y : x;
            break;
        case LaneGreater:
            v = !less && x != y ? max : 0;
            break;
        case LaneAtLeast:
            v = less ? 0 : max;
            break;
        case LaneAddSat:
        case LaneSubSat: {
            int sub = operation == LaneSubSat;
            v = sub ? x - y : x + y;
            if (unsign) {
                if (sub ? x < y : x > max - y) {
                    v = sub ? 0 : max;
                    saturated = 1;
                }
            } else if (((x ^ y) & sign) == (sub ? sign : 0) && ((x ^ v) & sign)) {
                v = x & sign ? sign : sign - 1;
                saturated = 1;
            }
            break;
        }
        case LaneHalf:
        case LaneRoundedHalf:
        case LaneHalfSub:
            // Supported widths through 32 bits leave room for the carry
            // and round bit. The low lane bits of a negative difference
            // after shifting are independent of the upper fill.
            if (!unsign) {
                x = sext(x, bits);
                y = sext(y, bits);
            }
            v = (operation == LaneHalfSub ? x - y : x + y + (operation == LaneRoundedHalf)) >> 1;
            break;
        case LaneDifference:
        case LaneAccDifference:
            v = less ? y - x : x - y;
            if (operation == LaneAccDifference)
                v += decode(dst + i, width);
            break;
        case LaneMultiply:
        case LaneAccProduct:
        case LaneSubProduct:
            v = x * y;
            if (operation != LaneMultiply) {
                u64 acc = decode(dst + i, width);
                v = operation == LaneAccProduct ? acc + v : acc - v;
            }
            break;
        default:
            fail("unknown packed operation", operation);
        }
        encode(dst + i, width, v);
    }
    for (unsigned i = bytes; i < 16; i++)
        dst[i] = 0;
    return saturated;
}
// A packed shift count is not reduced modulo the lane width. Avoid a host
// shift by 64, including the signed case and ARM's permitted full shifts.
static u64 lane_right(u64 x, unsigned width, u64 count, int arithmetic) {
    unsigned bits = 8 * width;
    if (count >= bits)
        return arithmetic && (x >> (bits - 1)) ? mask(width) : 0;
    return arithmetic ? sext(x >> count, bits - count) : x >> count;
}
