#include "float.h"
// Legacy SSE3: horizontal operations consume both operands left-to-right.
// ADDSUB instead subtracts in even lanes and adds in odd lanes.
static void sse_horizontal(u8 *dst, const u8 *src, unsigned op, unsigned w) {
    u8 result[16];
    for (unsigned i = 0; i < 16; i += w) {
        int alternating = op == 0xd0;
        const u8 *pair = (i < 8 ? dst : src) + 2 * (i % 8);
        u64 a = decode(alternating ? dst + i : pair, w);
        u64 b = decode(alternating ? src + i : pair + w, w);
        int add = alternating ? (int)((i / w) & 1) : op == 0x7c;
        encode(result + i, w, fp_binary(add ? FpAdd : FpSub, w, a, b));
    }
    move_vector(dst, result, 16);
}

// Legacy SSE instructions. Scalar arithmetic retains the other lanes,
// while scalar loads from memory clear them. MMX forms are separate.
static int sse_float_opcode(unsigned op, unsigned prefix) {
    int scalar = prefix == 0xf2 || prefix == 0xf3;
    if (op == 0x51 || (op >= 0x58 && op <= 0x5f && !(op == 0x5b && prefix == 0xf2)) || op == 0xc2)
        return 1;
    if (op == 0x2e || op == 0x2f)
        return !scalar;
    if (op == 0x10 || op == 0x11 || op == 0x2a || op == 0x2c || op == 0x2d)
        return scalar;
    return (op == 0xe6 && prefix) || (op == 0x7e && prefix == 0xf3) ||
           (op == 0xd6 && prefix == 0x66);
}
static int sse_predicate(unsigned code, unsigned order) {
    switch (code & 7) {
    case 0:
        return order == FpEqual;
    case 1:
        return order == FpLess;
    case 2:
        return order == FpLess || order == FpEqual;
    case 3:
        return order == FpUnordered;
    case 4:
        return order != FpEqual;
    case 5:
        return order != FpLess;
    case 6:
        return order == FpGreater || order == FpUnordered;
    default:
        return order != FpUnordered;
    }
}
static void sse_float(const X64Fetch *view, unsigned op, unsigned prefix, unsigned rex) {
    unsigned byte = FETCH(1);
    unsigned dst = ((byte >> 3) & 7) + 2 * (rex & 4);
    Operand other = {0};
    modrm(view, byte, rex, &other);
    if (pending_trap)
        return;
    unsigned code = op == 0xc2 ? FETCH(1) & 7 : 0;
    if (other.rip)
        other.addr += pc;
    unsigned w = prefix == 0x66 || prefix == 0xf2 ? 8 : 4;
    unsigned integer = rex & 8 ? 8 : 4;
    int scalar = prefix == 0xf2 || prefix == 0xf3;
    u8 *xmm = vectors[dst];
    if (op == 0x2a) {
        const u8 *p = other.memory ? cpu_access(other.addr, integer, R) : 0;
        if (other.memory && !p)
            return;
        u64 source = p ? decode(p, integer) : getreg(other.id, integer);
        encode(xmm, w, fp_from_integer(w, integer, 0, source));
        return;
    }
    int flag_compare = op == 0x2e || op == 0x2f;
    unsigned bytes = scalar || flag_compare ? w : 16;
    if (op == 0x5b || op == 0xe6)
        bytes = op == 0xe6 && prefix == 0xf3 ? 8 : 16;
    if ((op == 0x5a && !prefix) || op == 0x7e || op == 0xd6)
        bytes = 8;
    if (other.memory && bytes == 16 && (other.addr & 15))
        fail("unaligned x64 SSE floating point operand", other.addr);
    int store = op == 0x11 || op == 0xd6;
    u8 *v = other.memory ? cpu_access(other.addr, bytes, store ? W : R) : vectors[other.id];
    if (!v)
        return;
    if (store) {
        move_vector(v, xmm, bytes);
        if (!other.memory && op == 0xd6)
            encode(v + 8, 8, 0);
        return;
    }
    if (op == 0x10 || op == 0x7e) {
        move_vector(xmm, v, bytes);
        if (other.memory || op == 0x7e)
            for (unsigned i = bytes; i < 16; i++)
                xmm[i] = 0;
        return;
    }
    if (flag_compare) {
        unsigned order = fp_compare(w, decode(xmm, w), decode(v, w), op == 0x2f);
        overflow = negative = auxiliary = 0;
        parity = order == FpUnordered;
        zero = parity || order == FpEqual;
        carry = parity || order == FpLess;
        return;
    }
    if (op == 0x2c || op == 0x2d) {
        setreg(dst, integer,
               fp_to_integer(w, integer, 0, decode(v, w), op == 0x2c ? TowardZero : fp_rounding()));
        return;
    }
    u8 result[16] = {0};
    unsigned written = bytes;
    if (op == 0x5a) {
        for (unsigned i = 0; i < bytes / w; i++)
            encode(result + i * (12 - w), 12 - w, fp_convert(w, 12 - w, decode(v + i * w, w)));
        written = scalar ? 12 - w : 16;
    } else if (op == 0x5b || op == 0xe6) {
        // CVTDQ2P{S,D}, CVT(T)P{S,D}2DQ.
        w = op == 0x5b ? 4 : 8;
        int from_int = op == 0x5b ? !prefix : prefix == 0xf3;
        int truncate = op == 0x5b ? prefix == 0xf3 : prefix == 0x66;
        for (unsigned i = 0; i < 16 / w; i++) {
            if (from_int)
                encode(result + i * w, w, fp_from_integer(w, 4, 0, decode(v + i * 4, 4)));
            else
                encode(result + i * 4, 4,
                       fp_to_integer(w, 4, 0, decode(v + i * w, w),
                                     truncate ? TowardZero : fp_rounding()));
        }
        written = 16;
    } else {
        static const unsigned operations[] = {FpAdd, FpMul, 0, 0, FpSub, FpMin, FpDiv, FpMax};
        for (unsigned i = 0; i < bytes; i += w) {
            u64 a = decode(xmm + i, w), b = decode(v + i, w), value;
            if (op == 0x51)
                value = fp_sqrt(w, b);
            else if (op == 0xc2) {
                unsigned order = fp_compare(w, a, b, (code & 3) == 1 || (code & 3) == 2);
                value = -(u64)sse_predicate(code, order);
            } else
                value = fp_binary(operations[op - 0x58], w, a, b);
            encode(result + i, w, value);
        }
    }
    move_vector(xmm, result, written);
}
static void sse_control(const X64Fetch *view, unsigned byte, unsigned rex) {
    unsigned ext = (byte >> 3) & 7;
    if (byte >= 0xc0 || ext > 3)
        fail("unsupported x64 fence or state operation", byte);
    Operand other = {0};
    modrm(view, byte, rex, &other);
    if (pending_trap)
        return;
    if (other.rip)
        other.addr += pc;
    if (ext < 2) {
        fx_image(other.addr, ext, rex & 8);
        return;
    }
    u8 *p = cpu_access(other.addr, 4, ext == 2 ? R : W);
    if (!p)
        return;
    if (ext == 2)
        set_mxcsr(decode(p, 4));
    else
        encode(p, 4, fpu.mxcsr);
}
