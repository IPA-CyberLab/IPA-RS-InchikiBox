#include "float.h"
// An ARM64 scalar write clears all higher lanes of the destination.
static void scalar_write(unsigned d, unsigned width, u64 value) {
    encode(vectors[d], 8, value & mask(width));
    encode(vectors[d] + 8, 8, 0);
}
static u64 fp_immediate(unsigned w, unsigned imm) {
    const Format *f = format(w);
    unsigned biased = f->bias + ((imm & 64) ? -3 : 1) + ((imm >> 4) & 3);
    return (imm & 128 ? f->sign : 0) | ((u64)biased << f->fraction) |
           ((u64)(imm & 15) << (f->fraction - 4));
}
static int arm_float(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned w = (op & (1 << 22)) ? 8 : 4;
    u64 sign = format(w)->sign;
    if ((op & 0xff800000) == 0x1f000000) {
        u64 a = decode(vectors[n], w), b = decode(vectors[m], w);
        u64 c = decode(vectors[(op >> 10) & 31], w);
        if (op & (1 << 21)) {
            c ^= sign;
            a ^= sign;
        }
        if (op & (1 << 15))
            a ^= sign;
        scalar_write(d, w, fp_fused(w, a, b, c));
        return 1;
    }
    if ((op & 0x7fa00000) != 0x1e200000)
        return 0;
    u64 a = decode(vectors[n], w), b = decode(vectors[m], w);
    static const unsigned modes[] = {NearestEven, RoundUp, RoundDown, TowardZero, NearestAway};
    if ((op & 0x7fa0fc00) == 0x1e200000) {
        unsigned bytes = (op >> 31) ? 8 : 4;
        if (m == 2 || m == 3)
            scalar_write(d, w, fp_from_integer(w, bytes, m & 1, zr(n)));
        else if (!(m & 6) || m == 4 || m == 5) {
            u64 v = fp_to_integer(w, bytes, m & 1, a, modes[(m & 4) ? 4 : m >> 3]);
            if (d != 31)
                reg[d] = v;
        } else
            return 0; // FP-to-GPR moves are handled with the integer instructions.
        return 1;
    }
    if (op >> 31)
        return 0;
    if ((op & 0xffa01fe0) == 0x1e201000) {
        scalar_write(d, w, fp_immediate(w, (op >> 13) & 255));
        return 1;
    }
    unsigned cond = (op >> 12) & 15;
    if ((op & 0xffa00c00) == 0x1e200c00) {
        scalar_write(d, w, condition(cond) ? a : b);
        return 1;
    }
    int conditional = (op & 0xffa00c00) == 0x1e200400;
    if (conditional || (op & 0xffa0fc07) == 0x1e202000) {
        if (conditional && !condition(cond)) {
            negative = !!(op & 8);
            zero = !!(op & 4);
            carry = !!(op & 2);
            overflow = op & 1;
        } else {
            if (!conditional && (op & 8)) {
                if (m)
                    fail("invalid FCMP immediate", op);
                b = 0;
            }
            unsigned order = fp_compare(w, a, b, op & 16);
            negative = order == FpLess;
            zero = order == FpEqual;
            carry = order != FpLess;
            overflow = order == FpUnordered;
        }
        return 1;
    }
    if ((op & 0xffa00c00) == 0x1e200800) {
        static const unsigned operations[] = {FpMul, FpDiv,       FpAdd,       FpSub, FpMax,
                                              FpMin, FpMaxNumber, FpMinNumber, FpMul};
        if (cond >= sizeof operations / sizeof *operations)
            fail("unsupported A64 binary FP operation", op);
        u64 value = fp_binary(operations[cond], w, a, b);
        scalar_write(d, w, cond == 8 ? value ^ sign : value);
        return 1;
    }
    if ((op & 0xffa07c00) != 0x1e204000)
        return 0;
    unsigned code = (op >> 15) & 63;
    u64 value;
    switch (code) {
    case 0:
        value = a;
        break;
    case 1:
        value = a & ~sign;
        break;
    case 2:
        value = a ^ sign;
        break;
    case 3:
        value = fp_sqrt(w, a);
        break;
    case 4:
    case 5:
        if ((code == 4) == (w == 4))
            fail("invalid A64 FCVT precision", op);
        value = fp_convert(w, 12 - w, a);
        w = 12 - w;
        break;
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
        value = fp_integral(w, a, modes[code - 8], 0);
        break;
    case 14:
    case 15:
        value = fp_integral(w, a, fp_rounding(), code == 14);
        break;
    default:
        fail("unsupported A64 unary FP operation", op);
    }
    scalar_write(d, w, value);
    return 1;
}
