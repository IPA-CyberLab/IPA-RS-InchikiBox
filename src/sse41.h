// Legacy 66 0F 38 integer forms. A PMOVSX/ZX source can be narrower
// than the result. Validate only bytes the instruction actually reads.
typedef struct {
    u8 from, to;
} XmmExtend;
static const XmmExtend xmm_extensions[] = {{1, 2}, {1, 4}, {1, 8}, {2, 4}, {2, 8}, {4, 8}};
static unsigned sse41_bytes(unsigned op) {
    unsigned shape = (op & ~0x10u) - 0x20;
    if (shape < 6) {
        XmmExtend size = xmm_extensions[shape];
        return 16 * size.from / size.to;
    }
    if (op == 0x17 || op == 0x28 || op == 0x29 || op == 0x2b || (op >= 0x38 && op <= 0x41))
        return 16;
    return 0;
}
static void sse41_integer(u8 *dst, const u8 *src, unsigned op) {
    unsigned shape = (op & ~0x10u) - 0x20;
    if (shape < 6) {
        XmmExtend size = xmm_extensions[shape];
        // Work from high lanes down so the source may be the destination.
        for (unsigned i = 16 / size.to; i--;) {
            u64 value = decode(src + i * size.from, size.from);
            if (!(op & 0x10))
                value = sext(value, 8 * size.from);
            encode(dst + i * size.to, size.to, value);
        }
    } else if (op == 0x17) { // PTEST leaves both inputs untouched.
        unsigned both = 0, other = 0;
        for (unsigned i = 0; i < 16; i++) {
            both |= dst[i] & src[i];
            other |= ~dst[i] & src[i];
        }
        zero = !both;
        carry = !other;
        auxiliary = negative = parity = overflow = 0;
    } else if (op == 0x28) { // PMULDQ takes dwords 0 and 2.
        for (unsigned i = 0; i < 16; i += 8) {
            u64 a = sext(decode(dst + i, 4), 32), b = sext(decode(src + i, 4), 32);
            encode(dst + i, 8, a * b);
        }
    } else if (op == 0x29)
        lanes(dst, dst, src, 8, 16, VectorEqual);
    else if (op == 0x2b)
        sse_pack(dst, src, op);
    else if (op >= 0x38 && op <= 0x3f) {
        static const u8 widths[] = {1, 4, 2, 4}; // signed byte/dword, unsigned word/dword
        packed_lanes(dst, dst, src, widths[op & 3], 16, op & 4 ? LaneMax : LaneMin, op & 2);
    } else if (op == 0x40)
        packed_lanes(dst, dst, src, 4, 16, LaneMultiply, 0);
    else if (op == 0x41) { // PHMINPOSUW prefers the first equal minimum.
        unsigned index = 0, min = decode(src, 2);
        for (unsigned i = 1; i < 8; i++) {
            unsigned word = decode(src + 2 * i, 2);
            if (word < min) {
                min = word;
                index = i;
            }
        }
        encode(dst, 8, min | (index << 16));
        encode(dst + 8, 8, 0);
    } else
        fail("unsupported x64 SIMD integer opcode", op);
}
