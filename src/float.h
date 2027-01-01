#pragma once
#include "fpstate.h"
// Finite values are integers times powers of two. Keep exact products,
// align with a sticky bit for additions, then round once to the destination.
typedef unsigned __int128 Magnitude;
typedef struct {
    unsigned fraction;
    int bias;
    u64 sign, inf, quiet;
} Format;
static const Format single = {23, 127, 0x80000000, 0x7f800000, 0x400000};
static const Format binary64 = {52, 1023, 1ul << 63, 0x7ff0000000000000ul, 1ul << 51};
static const Format *format(unsigned bytes) {
    return bytes == 4 ? &single : &binary64;
}
typedef struct {
    u64 bits, significand;
    int scale;
    unsigned sign;
} Real;
enum { FpAdd, FpSub, FpMul, FpDiv, FpMin, FpMax, FpMinNumber, FpMaxNumber };
enum { FpEqual, FpLess, FpGreater, FpUnordered };
static Real unpack_operand(const Format *f, u64 bits, int report_denormal) {
    u64 hidden = 1ul << f->fraction;
    unsigned exponent = (bits & f->inf) >> f->fraction;
    u64 fraction = bits & (hidden - 1);
    if (!exponent && fraction) {
        if (arm ? (fpu.fpcr & (1u << 24)) : (fpu.mxcsr & 64)) {
            bits &= f->sign;
            fraction = 0;
            if (arm)
                fp_status(FpDenormal);
        } else if (!arm && report_denormal)
            fp_status(FpDenormal);
    }
    int scale = (int)(exponent ? exponent : 1) - f->bias - (int)f->fraction;
    return (Real){bits, fraction | (exponent ? hidden : 0), scale, !!(bits & f->sign)};
}
static Real unpack_fp(const Format *f, u64 bits) {
    return unpack_operand(f, bits, 1);
}
static int fp_nan(const Format *f, Real x) {
    return (x.bits & (f->sign - 1)) > f->inf;
}
static int fp_snan(const Format *f, Real x) {
    return fp_nan(f, x) && !(x.bits & f->quiet);
}
static int fp_infinite(const Format *f, Real x) {
    return (x.bits & (f->sign - 1)) == f->inf;
}
static u64 invalid_fp(const Format *f) {
    fp_status(FpInvalid);
    return f->inf | f->quiet | (arm ? 0 : f->sign);
}
static u64 propagate_nan(const Format *f, Real a, Real b) {
    int sa = fp_snan(f, a), sb = fp_snan(f, b);
    if (sa || sb)
        fp_status(FpInvalid);
    if (arm && (fpu.fpcr & (1u << 25)))
        return f->inf | f->quiet;
    if (arm && !sa && sb)
        return b.bits | f->quiet;
    return (fp_nan(f, a) ? a.bits : b.bits) | f->quiet;
}
static unsigned highest(Magnitude x) {
    u64 high = x >> 64;
    return high ? 127u - __builtin_clzll(high) : 63u - __builtin_clzll((u64)x);
}
static Magnitude shrink(Magnitude v, unsigned shift) {
    if (!shift)
        return v;
    if (shift >= 128)
        return v != 0;
    return (v >> shift) | !!(v << (128 - shift));
}
// For a right shift, retain the half bit separately from all lower bits.
static Magnitude round_integer(Magnitude v, int shift, unsigned sign, unsigned mode,
                               unsigned *lost) {
    if (shift <= 0)
        return v << -shift;
    Magnitude integer = shift >= 128 ? 0 : v >> shift;
    unsigned half = shift <= 128 && ((v >> (shift - 1)) & 1);
    unsigned lower = shift > 128 ? !!v : shift == 1 ? 0 : !!(v << (129 - shift));
    *lost = half | lower;
    if (!*lost)
        return integer;
    if (mode == NearestEven)
        return integer + (half && (lower || (integer & 1)));
    if (mode == NearestAway)
        return integer + half;
    return integer + (mode == (sign ? RoundDown : RoundUp));
}
static u64 pack_fp(const Format *f, unsigned sign, Magnitude value, int scale) {
    u64 sign_bit = sign ? f->sign : 0;
    if (!value)
        return sign_bit;
    int exponent = scale + (int)highest(value), minimum = 1 - f->bias;
    unsigned mode = fp_rounding(), lost = 0;
    int tiny = exponent < minimum;
    if (tiny && arm && (fpu.fpcr & (1u << 24))) {
        fp_status(FpUnderflow);
        return sign_bit;
    }
    if (tiny)
        exponent = minimum;
    u64 hidden = 1ul << f->fraction;
    u64 sig = round_integer(value, exponent - (int)f->fraction - scale, sign, mode, &lost);
    if (sig == 2 * hidden) {
        exponent++;
        sig = hidden;
    }
    if (exponent > f->bias) {
        fp_status(FpOverflow | FpInexact);
        int infinite = mode == NearestEven || mode == (sign ? RoundDown : RoundUp);
        return sign_bit | (f->inf - !infinite);
    }
    if (!arm && tiny && (fpu.mxcsr & 0x8000)) {
        fp_status(FpUnderflow | FpInexact);
        return sign_bit;
    }
    if (lost)
        fp_status(FpInexact | (tiny ? FpUnderflow : 0));
    return sign_bit | (((u64)(exponent + f->bias - 1) << f->fraction) + sig);
}
// The largest exact significand here is a 106-bit binary64 product.
// Position its top bit at 125, leaving room for carry and cancellation.
static u64 fp_sum(const Format *f, unsigned sa, Magnitude a, int ea, unsigned sb, Magnitude b,
                  int eb) {
    if (!a && !b)
        return (sa == sb ? sa : fp_rounding() == RoundDown) ? f->sign : 0;
    if (!a)
        return pack_fp(f, sb, b, eb);
    if (!b)
        return pack_fp(f, sa, a, ea);
    unsigned la = 125 - highest(a), lb = 125 - highest(b);
    a <<= la;
    b <<= lb;
    ea -= (int)la;
    eb -= (int)lb;
    if (ea < eb) {
        a = shrink(a, eb - ea);
        ea = eb;
    } else
        b = shrink(b, ea - eb);
    if (sa == sb)
        return pack_fp(f, sa, a + b, ea);
    if (a == b)
        return fp_rounding() == RoundDown ? f->sign : 0;
    return a > b ? pack_fp(f, sa, a - b, ea) : pack_fp(f, sb, b - a, ea);
}
static unsigned fp_order(const Format *f, Real a, Real b) {
    if (fp_nan(f, a) || fp_nan(f, b))
        return FpUnordered;
    if (a.bits == b.bits || (!a.significand && !b.significand))
        return FpEqual;
    if (a.sign != b.sign)
        return a.sign ? FpLess : FpGreater;
    return ((a.bits < b.bits) != a.sign) ? FpLess : FpGreater;
}
static unsigned fp_compare(unsigned width, u64 x, u64 y, int signaling) {
    const Format *f = format(width);
    Real a = unpack_fp(f, x), b = unpack_fp(f, y);
    unsigned order = fp_order(f, a, b);
    if (order == FpUnordered && (signaling || fp_snan(f, a) || fp_snan(f, b)))
        fp_status(FpInvalid);
    return order;
}
static u64 fp_binary(unsigned op, unsigned width, u64 x, u64 y) {
    const Format *f = format(width);
    Real a = unpack_fp(f, x), b = unpack_fp(f, y);
    int nan_a = fp_nan(f, a), nan_b = fp_nan(f, b);
    if (op >= FpMin) {
        int min = op == FpMin || op == FpMinNumber;
        unsigned order = fp_order(f, a, b);
        if (!arm && order == FpUnordered) {
            fp_status(FpInvalid);
            return b.bits;
        }
        if (order != FpUnordered) {
            if (order == FpEqual)
                return !arm ? b.bits : min ? a.bits | b.bits : a.bits & b.bits;
            return order == (min ? FpLess : FpGreater) ? a.bits : b.bits;
        }
        if (op >= FpMinNumber && nan_a != nan_b && !fp_snan(f, a) && !fp_snan(f, b))
            return nan_a ? b.bits : a.bits;
    }
    if (nan_a || nan_b)
        return propagate_nan(f, a, b);
    int ia = fp_infinite(f, a), ib = fp_infinite(f, b);
    unsigned sign = a.sign ^ b.sign;
    u64 signed_zero = sign ? f->sign : 0;
    if (op == FpAdd || op == FpSub) {
        if (op == FpSub) {
            b.sign ^= 1;
            b.bits ^= f->sign;
        }
        if (ia || ib) {
            if (ia && ib && a.sign != b.sign)
                return invalid_fp(f);
            return ia ? a.bits : b.bits;
        }
        return fp_sum(f, a.sign, a.significand, a.scale, b.sign, b.significand, b.scale);
    }
    if (op == FpMul) {
        if (ia || ib)
            return !a.significand || !b.significand ? invalid_fp(f) : signed_zero | f->inf;
        return pack_fp(f, sign, (Magnitude)a.significand * b.significand, a.scale + b.scale);
    }
    if (op != FpDiv)
        fail("unknown floating-point operation", op);
    if ((ia && ib) || (!a.significand && !b.significand))
        return invalid_fp(f);
    if (ib || !a.significand)
        return signed_zero;
    if (ia || !b.significand) {
        if (!ia)
            fp_status(FpDivide);
        return signed_zero | f->inf;
    }
    // Normalize before division even for subnormals. Compute a bounded
    // quotient with three guard bits, then fold in the remaining fraction.
    int la = highest(a.significand), lb = highest(b.significand);
    u64 r = a.significand << (f->fraction - la), den = b.significand << (f->fraction - lb);
    int bits = f->fraction + 4;
    u64 quotient = 0;
    for (int i = 0; i <= bits; i++) {
        quotient = (quotient << 1) | (r >= den);
        if (r >= den)
            r -= den;
        r <<= 1;
    }
    return pack_fp(f, sign, quotient | !!r, a.scale - b.scale + la - lb - bits);
}
// v has its highest bit at 2*bits or 2*bits+1 (bits <= 63).
// Retain the exact remainder for rounding at the widest precision.
static Magnitude integer_root(Magnitude v, unsigned bits, Magnitude *remainder) {
    Magnitude root = 0, bit = (Magnitude)1 << (2 * bits);
    while (bit) {
        if (v >= root + bit) {
            v -= root + bit;
            root = (root >> 1) + bit;
        } else
            root >>= 1;
        bit >>= 2;
    }
    *remainder = v;
    return root;
}
static u64 fp_sqrt(unsigned width, u64 x) {
    const Format *f = format(width);
    Real a = unpack_fp(f, x);
    if (fp_nan(f, a))
        return propagate_nan(f, a, a);
    if (!a.significand)
        return a.bits;
    if (a.sign)
        return invalid_fp(f);
    if (fp_infinite(f, a))
        return a.bits;
    int top = highest(a.significand), exp = top + a.scale;
    unsigned bits = f->fraction + 4;
    unsigned odd = exp & 1;
    Magnitude v = (Magnitude)a.significand << (2 * bits + odd - top);
    Magnitude remainder;
    Magnitude root = integer_root(v, bits, &remainder);
    return pack_fp(f, 0, root | !!remainder, (exp - (int)odd) / 2 - (int)bits);
}
static u64 fp_convert(unsigned src, unsigned dst, u64 raw) {
    const Format *from = format(src), *to = format(dst);
    Real a = unpack_fp(from, raw);
    u64 sign = a.sign ? to->sign : 0;
    if (fp_nan(from, a)) {
        u64 quiet = propagate_nan(from, a, a);
        u64 payload = quiet & ((1ul << from->fraction) - 1);
        if (src > dst)
            payload >>= from->fraction - to->fraction;
        else
            payload <<= to->fraction - from->fraction;
        return (quiet & from->sign ? to->sign : 0) | to->inf | payload;
    }
    if (fp_infinite(from, a))
        return sign | to->inf;
    return pack_fp(to, a.sign, a.significand, a.scale);
}
static u64 fp_from_integer(unsigned width, unsigned bytes, int unsig, u64 value) {
    u64 mask_bits = ~0ul >> (64 - 8 * bytes);
    unsigned negative = !unsig && (value >> (8 * bytes - 1) & 1);
    return pack_fp(format(width), negative, (negative ? -value : value) & mask_bits, 0);
}
static u64 fp_to_integer(unsigned width, unsigned bytes, int unsig, u64 bits, unsigned mode) {
    const Format *f = format(width);
    Real a = unpack_fp(f, bits);
    u64 high = 1ul << (8 * bytes - 1);
    u64 bound = unsig ? (a.sign ? 0 : 2 * high - 1) : high - !a.sign;
    unsigned lost = 0;
    // A 64-bit or larger left shift cannot yield a representable integer.
    Magnitude value = a.scale >= 64 ? (Magnitude)1 << 64
                                    : round_integer(a.significand, -a.scale, a.sign, mode, &lost);
    if (value > bound || fp_infinite(f, a) || fp_nan(f, a)) {
        fp_status(FpInvalid);
        if (!arm)
            return high;
        if (fp_nan(f, a))
            return 0;
        return bound;
    }
    if (lost)
        fp_status(FpInexact);
    return (a.sign ? -(u64)value : (u64)value) & (2 * high - 1);
}
static u64 fp_integral(unsigned width, u64 bits, unsigned mode, int exact) {
    const Format *f = format(width);
    // SSE4.1 ROUND* honors DAZ but never raises the denormal operand flag.
    // ARM's input denormal flag under FZ is independent of that rule.
    Real a = unpack_operand(f, bits, 0);
    if (fp_nan(f, a))
        return propagate_nan(f, a, a);
    if (a.scale >= 0 || !a.significand || fp_infinite(f, a))
        return a.bits;
    unsigned lost = 0;
    u64 n = round_integer(a.significand, -a.scale, a.sign, mode, &lost);
    if (lost && exact)
        fp_status(FpInexact);
    return pack_fp(f, a.sign, n, 0);
}
static u64 fp_fused(unsigned width, u64 x, u64 y, u64 add) {
    const Format *f = format(width);
    Real a = unpack_fp(f, x), b = unpack_fp(f, y), c = unpack_fp(f, add);
    int product_inf = fp_infinite(f, a) || fp_infinite(f, b);
    if (fp_snan(f, c))
        return propagate_nan(f, c, c);
    if (fp_snan(f, a) || fp_snan(f, b))
        return propagate_nan(f, a, b);
    if (product_inf && (!a.significand || !b.significand))
        return invalid_fp(f);
    if (fp_nan(f, c))
        return propagate_nan(f, c, c);
    if (fp_nan(f, a) || fp_nan(f, b))
        return propagate_nan(f, a, b);
    unsigned sign = a.sign ^ b.sign;
    if (product_inf) {
        if (fp_infinite(f, c) && c.sign != sign)
            return invalid_fp(f);
        return (sign ? f->sign : 0) | f->inf;
    }
    if (fp_infinite(f, c))
        return c.bits;
    return fp_sum(f, sign, (Magnitude)a.significand * b.significand, a.scale + b.scale, c.sign,
                  c.significand, c.scale);
}
