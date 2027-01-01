#pragma once
#include "float.h"
// x87 has an explicit integer bit and a 15-bit exponent. Maintain both
// even for unusual bit patterns loaded from an 80-bit memory operand.
typedef struct {
    u64 sig;
    u16 high;
} Extended;
enum { ExtBias = 16383, ExtInf = 32767, X87C1 = 0x200, X87Stack = 0x40 };
#define EXT_INTEGER (1ul << 63)
#define EXT_QUIET (1ul << 62)
static const Extended ext_indefinite = {EXT_INTEGER | EXT_QUIET, 0xffff};
static Extended ext_read(const u8 *p) {
    return (Extended){decode(p, 8), decode(p + 8, 2)};
}
static void ext_write(u8 *p, Extended x) {
    encode(p, 8, x.sig);
    encode(p + 8, 2, x.high);
}
static int ext_scale(Extended x) {
    unsigned exponent = x.high & ExtInf;
    return (int)(exponent ? exponent : 1) - ExtBias - 63;
}
static Extended ext_normal(unsigned sign, u64 magnitude, int scale) {
    if (!magnitude)
        return (Extended){0, sign << 15};
    unsigned shift = __builtin_clzll(magnitude);
    return (Extended){magnitude << shift, (sign << 15) | (ExtBias + 63 + scale - (int)shift)};
}
static Extended ext_integer(unsigned width, u64 raw) {
    unsigned negative = raw >> (width * 8 - 1);
    return ext_normal(negative, negative ? -raw & mask(width) : raw, 0);
}
static Extended ext_float(unsigned width, u64 bits) {
    const Format *f = format(width);
    unsigned sign = !!(bits & f->sign);
    unsigned biased = (bits & f->inf) >> f->fraction;
    u64 hidden = 1ul << f->fraction, fraction = bits & (hidden - 1);
    if ((bits & f->inf) == f->inf) {
        if (fraction && !(fraction & f->quiet)) {
            fpu.status |= FpInvalid;
            fraction |= f->quiet;
        }
        return (Extended){EXT_INTEGER | (fraction << (63 - f->fraction)), (sign << 15) | ExtInf};
    }
    if (!biased && fraction)
        fpu.status |= FpDenormal;
    int scale = (int)(biased ? biased : 1) - f->bias - (int)f->fraction;
    return ext_normal(sign, fraction | (biased ? hidden : 0), scale);
}
static int ext_unsupported(Extended x) {
    return (x.high & ExtInf) && !(x.sig & EXT_INTEGER);
}
static void ext_inexact(u64 sig, int shift, Magnitude result) {
    fpu.status |= FpInexact;
    if (result > (shift >= 64 ? 0 : sig >> shift))
        fpu.status |= X87C1;
}
static u64 ext_to_integer(Extended x, unsigned width, int trunc) {
    u64 limit = 1ul << (width * 8 - 1);
    int scale = ext_scale(x);
    unsigned sign = x.high >> 15;
    if (!ext_unsupported(x) && scale <= 0) {
        unsigned lost = 0, mode = trunc ? TowardZero : (fpu.control >> 10) & 3;
        Magnitude result = round_integer(x.sig, -scale, sign, mode, &lost);
        if (result <= limit - 1 + sign) {
            if (lost)
                ext_inexact(x.sig, -scale, result);
            return (sign ? -(u64)result : (u64)result) & mask(width);
        }
    }
    fpu.status |= FpInvalid;
    return limit;
}
// Called only for inexact results below the smallest normal. Test
// tininess after rounding with the exponent still unrestricted. A carry
// out of the previous binade is possible only from this one extra bit.
static int ext_underflows(Magnitude value, int shift, unsigned sign, unsigned mode,
                          unsigned precision) {
    unsigned discarded = 0;
    return round_integer(value, shift - 1, sign, mode, &discarded) < ((Magnitude)1 << precision);
}
static u64 ext_to_float(Extended x, unsigned width) {
    const Format *f = format(width);
    unsigned sign = x.high >> 15;
    u64 signbit = sign ? f->sign : 0;
    if (ext_unsupported(x)) {
        fpu.status |= FpInvalid;
        return f->sign | f->inf | f->quiet;
    }
    if ((x.high & ExtInf) == ExtInf) {
        if (x.sig == EXT_INTEGER)
            return signbit | f->inf;
        if (!(x.sig & EXT_QUIET))
            fpu.status |= FpInvalid;
        return signbit | f->inf | f->quiet | ((x.sig & ~EXT_INTEGER) >> (63 - f->fraction));
    }
    if (!x.sig)
        return signbit;
    int scale = ext_scale(x), exponent = scale + (int)highest(x.sig);
    int tiny = exponent < 1 - f->bias;
    if (tiny)
        exponent = 1 - f->bias;
    int shift = exponent - (int)f->fraction - scale;
    unsigned lost = 0, mode = (fpu.control >> 10) & 3;
    u64 rounded = round_integer(x.sig, shift, sign, mode, &lost), value = rounded;
    if (value == (2ul << f->fraction)) {
        value >>= 1;
        exponent++;
    }
    if (exponent > f->bias) {
        int inf = mode == NearestEven || mode == (sign ? RoundDown : RoundUp);
        fpu.status |= FpOverflow | FpInexact | (inf ? X87C1 : 0);
        return signbit | (f->inf - !inf);
    }
    if (lost) {
        // Compare the magnitude before any carry normalization.
        ext_inexact(x.sig, shift, rounded);
        if (tiny && ext_underflows(x.sig, shift, sign, mode, f->fraction + 1))
            fpu.status |= FpUnderflow;
    }
    return signbit | (((u64)(exponent + f->bias - 1) << f->fraction) + value);
}
