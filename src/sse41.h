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

// In the variable forms XMM0 may also be the destination. Sample each
// lane's sign before writing that lane. No FP interpretation of NaN bits.
static void sse41_blend(u8 *dst, const u8 *src, unsigned width, int variable, unsigned imm) {
    for (unsigned i = 0; i < 16; i += width) {
        unsigned select = variable ? vectors[0][i + width - 1] >> 7 : (imm >> (i / width)) & 1;
        if (select)
            move_vector(dst + i, src + i, width);
    }
}
static void sse41_sad(u8 *dst, const u8 *src, unsigned imm) {
    // Sliding 4-byte windows overlap, so defer all destination writes.
    u8 out[16];
    const u8 *window = dst + (imm & 4);
    const u8 *block = src + 4 * (imm & 3);
    for (unsigned i = 0; i < 8; i++) {
        unsigned sum = 0;
        for (unsigned j = 0; j < 4; j++) {
            unsigned a = window[i + j], b = block[j];
            sum += a > b ? a - b : b - a;
        }
        encode(out + i * 2, 2, sum);
    }
    move_vector(dst, out, 16);
}

// Input masking happens before multiplication. Never fuse the products
// into the additions. Even a fully masked output still updates MXCSR.
static void sse41_dot(u8 *dst, const u8 *src, unsigned w, unsigned imm) {
    u64 products[4] = {0};
    unsigned n = 16 / w;
    for (unsigned lane = 0; lane < n; lane++)
        if (imm & (16u << lane))
            products[lane] =
                fp_binary(FpMul, w, decode(dst + lane * w, w), decode(src + lane * w, w));
    u64 sum = fp_binary(FpAdd, w, products[0], products[1]);
    if (n == 4) {
        u64 hi = fp_binary(FpAdd, w, products[2], products[3]);
        sum = fp_binary(FpAdd, w, sum, hi);
    }
    for (unsigned lane = 0; lane < n; lane++)
        encode(dst + lane * w, w, imm & (1u << lane) ? sum : 0);
}

// The legacy PEXTRW (0F C5) reverses the register roles of 0F 3A 15
// and does not accept a memory destination. For all other forms ModRM.reg
// names the vector. An immediate is part of the RIP-relative base.
static void sse_element(const X64Fetch *view, unsigned op, unsigned rex) {
    unsigned byte = FETCH(1), id = ((byte >> 3) & 7) + 2 * (rex & 4);
    if (op == 0xc5 && byte < 0xc0)
        fail("x64 PEXTRW requires register", byte);
    Operand other = {0};
    modrm(view, byte, rex, &other);
    if (pending_trap)
        return;
    unsigned imm = FETCH(1);
    if (other.rip)
        other.addr += pc;
    if (op == 0xc5) {
        setreg(id, 4, decode(vectors[other.id] + (imm & 7) * 2, 2));
        return;
    }
    u8 *v = vectors[id];
    if (op == 0x21) { // INSERTPS is a bit copy, even for a signalling NaN.
        const u8 *from =
            other.memory ? cpu_access(other.addr, 4, R) : vectors[other.id] + 4 * (imm >> 6);
        if (!from)
            return;
        u32 bits = decode(from, 4);
        encode(v + 4 * ((imm >> 4) & 3), 4, bits);
        for (unsigned i = 0; i < 4; i++)
            if (imm & (1u << i))
                encode(v + i * 4, 4, 0);
        return;
    }
    unsigned w;
    if (op == 0x14 || op == 0x20)
        w = 1;
    else if (op == 0x15 || op == 0xc4)
        w = 2;
    else if (op == 0x17)
        w = 4;
    else if (op == 0x16 || op == 0x22)
        w = rex & 8 ? 8 : 4;
    else
        fail("unsupported x64 element opcode", op);
    u8 *lane = v + (imm % (16 / w)) * w;
    if (op <= 0x17) { // PEXTRB/W/D/Q, EXTRACTPS. Register writes zero-extend.
        put(other, other.memory ? w : 8, decode(lane, w));
    } else { // PINSRB/W/D/Q. Low bits of a GPR, never AH/CH/DH/BH.
        const u8 *p = other.memory ? cpu_access(other.addr, w, R) : 0;
        if (other.memory && !p)
            return;
        encode(lane, w, p ? decode(p, w) : reg[other.id]);
    }
}
