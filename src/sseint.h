// Legacy SSE2 two-operand integer operations with the mandatory 66 prefix.
typedef struct {
    u8 operation, width, unsign;
} PackedSse;
static const PackedSse packed_sse[256] = {
    [0x64] = {LaneGreater, 1, 0},     [0x65] = {LaneGreater, 2, 0},
    [0x66] = {LaneGreater, 4, 0},     [0xd5] = {LaneMultiply, 2, 0},
    [0xd8] = {LaneSubSat, 1, 1},      [0xd9] = {LaneSubSat, 2, 1},
    [0xda] = {LaneMin, 1, 1},         [0xde] = {LaneMax, 1, 1},
    [0xdc] = {LaneAddSat, 1, 1},      [0xdd] = {LaneAddSat, 2, 1},
    [0xe0] = {LaneRoundedHalf, 1, 1}, [0xe3] = {LaneRoundedHalf, 2, 1},
    [0xe8] = {LaneSubSat, 1, 0},      [0xe9] = {LaneSubSat, 2, 0},
    [0xea] = {LaneMin, 2, 0},         [0xee] = {LaneMax, 2, 0},
    [0xec] = {LaneAddSat, 1, 0},      [0xed] = {LaneAddSat, 2, 0}};
// PACKSSWB, PACKUSWB, PACKSSDW and PACKUSDW. In every case the source is signed.
// Clamping is done at the source width, before encoding at half width.
static void sse_pack(u8 *dst, const u8 *src, unsigned op) {
    unsigned width = op == 0x6b || op == 0x2b ? 2 : 1;
    int unsign = op == 0x67 || op == 0x2b;
    long bound = 1l << (8 * width - !unsign);
    long lower = unsign ? 0 : -bound;
    u8 out[16];
    for (unsigned i = 0; i < 16; i += width) {
        const u8 *from = i < 8 ? dst : src;
        long x = (long)sext(decode(from + 2 * (i % 8), 2 * width), 16 * width);
        encode(out + i, width, x < lower ? lower : x >= bound ? bound - 1 : x);
    }
    move_vector(dst, out, 16);
}
// PMADDWD adds signed products modulo 2^32. Unsigned host arithmetic
// also covers the one case that would overflow a signed 32-bit sum.
static void sse_product(u8 *dst, const u8 *src, unsigned op) {
    u8 out[16];
    if (op == 0xf4) { // PMULUDQ uses the even lanes only.
        for (unsigned i = 0; i < 16; i += 8)
            encode(out + i, 8, decode(dst + i, 4) * decode(src + i, 4));
    } else if (op == 0xf6) { // PSADBW
        for (unsigned i = 0; i < 16; i += 8) {
            unsigned sum = 0;
            for (unsigned j = i; j < i + 8; j++)
                sum += dst[j] < src[j] ? src[j] - dst[j] : dst[j] - src[j];
            encode(out + i, 8, sum);
        }
    } else {
        u64 previous = 0;
        for (unsigned i = 0; i < 16; i += 2) {
            u64 x = decode(dst + i, 2), y = decode(src + i, 2);
            if (op != 0xe4) {
                x = sext(x, 16);
                y = sext(y, 16);
            }
            if (op != 0xf5) // PMULHUW and PMULHW
                encode(out + i, 2, (x * y) >> 16);
            else if (i & 2)
                encode(out + i - 2, 4, previous + x * y);
            else
                previous = x * y;
        }
    }
    move_vector(dst, out, 16);
}
// The immediate form uses ModR/M.reg for the operation and ModR/M.r/m
// for the XMM destination. The register/memory form reads one complete
// low qword for the count, shared by every destination lane.
static void sse_shift(u8 *dst, unsigned width, unsigned kind, u64 count) {
    if (width == 8 && (kind == 3 || kind == 7)) { // PSRLDQ, PSLLDQ
        unsigned offset = count > 16 ? 16 : count;
        u8 out[16] = {0};
        if (kind == 3)
            move_vector(out, dst + offset, 16 - offset);
        else
            move_vector(out + offset, dst, 16 - offset);
        move_vector(dst, out, 16);
        return;
    }
    if (kind != 2 && kind != 6 && (kind != 4 || width == 8))
        fail("unsupported x64 SSE packed shift", kind);
    for (unsigned i = 0; i < 16; i += width) {
        u64 x = decode(dst + i, width);
        u64 v = kind == 6 ? (count >= width * 8 ? 0 : x << count)
                          : lane_right(x, width, count, kind == 4);
        encode(dst + i, width, v);
    }
}
