// Arithmetic keeps 24, 53 or 64 significant bits according to PC. All
// three choices retain the full x87 exponent range until a store narrows it.
static Extended ext_pack(unsigned sign, Magnitude value, int scale) {
    u16 high = sign << 15;
    if (!value)
        return (Extended){0, high};
    unsigned pc_field = (fpu.control >> 8) & 3;
    unsigned precision = pc_field == 0 ? 24 : pc_field == 2 ? 53 : 64;
    unsigned mode = (fpu.control >> 10) & 3, lost = 0;
    int exponent = scale + (int)highest(value);
    int tiny = exponent < 1 - ExtBias;
    if (tiny)
        exponent = 1 - ExtBias;
    int shift = exponent + 1 - (int)precision - scale;
    Magnitude sig = round_integer(value, shift, sign, mode, &lost);
    if (lost) {
        fpu.status |= FpInexact;
        if (tiny && ext_underflows(value, shift, sign, mode, precision))
            fpu.status |= FpUnderflow;
        if (sig > (shift >= 128 ? 0 : value >> shift))
            fpu.status |= X87C1;
    }
    if (sig == ((Magnitude)1 << precision)) {
        sig >>= 1;
        ++exponent;
    }
    if (exponent > ExtBias) {
        int inf = mode == NearestEven || mode == (sign ? RoundDown : RoundUp);
        fpu.status |= FpOverflow | FpInexact;
        fpu.status = (fpu.status & ~X87C1) | (inf ? X87C1 : 0);
        return inf ? (Extended){EXT_INTEGER, high | ExtInf}
                   : (Extended){~0ul << (64 - precision), high | (ExtInf - 1)};
    }
    u64 bits = (u64)sig << (64 - precision);
    return (Extended){bits, high | ((bits & EXT_INTEGER) ? exponent + ExtBias : 0)};
}
static Extended ext_sum(Extended a, Extended b) {
    unsigned sa = a.high >> 15, sb = b.high >> 15;
    int down = ((fpu.control >> 10) & 3) == RoundDown;
    if (!a.sig && !b.sig)
        return (Extended){0, (sa == sb ? sa : (unsigned)down) << 15};
    if (!b.sig)
        return ext_pack(sa, a.sig, ext_scale(a));
    if (!a.sig)
        return ext_pack(sb, b.sig, ext_scale(b));
    // Position both leading bits at 126. This leaves space for a carry
    // and preserves exact cancellation of nearby 64-bit significands.
    unsigned la = 126 - highest(a.sig), lb = 126 - highest(b.sig);
    Magnitude x = (Magnitude)a.sig << la, y = (Magnitude)b.sig << lb;
    int ea = ext_scale(a) - (int)la, eb = ext_scale(b) - (int)lb;
    if (ea < eb) {
        x = shrink(x, eb - ea);
        ea = eb;
    } else
        y = shrink(y, ea - eb);
    if (sa == sb)
        return ext_pack(sa, x + y, ea);
    if (x == y)
        return (Extended){0, down << 15};
    return x > y ? ext_pack(sa, x - y, ea) : ext_pack(sb, y - x, ea);
}
static int ext_nan(Extended v) {
    return (v.high & ExtInf) == ExtInf && v.sig != EXT_INTEGER;
}
static int ext_snan(Extended v) {
    return ext_nan(v) && !(v.sig & EXT_QUIET);
}
static Extended ext_invalid(void) {
    fpu.status |= FpInvalid;
    return ext_indefinite;
}
static void ext_denormal(Extended a, Extended b) {
    if ((!(a.high & ExtInf) && a.sig) || (!(b.high & ExtInf) && b.sig))
        fpu.status |= FpDenormal;
}
// FRNDINT uses RC only. The integral result stays in extended format
// even when PC limits later arithmetic to 24 or 53 significant bits.
static Extended ext_round_integral(Extended x) {
    if (ext_unsupported(x))
        return ext_invalid();
    if (ext_snan(x)) {
        fpu.status |= FpInvalid;
        x.sig |= EXT_QUIET;
    }
    int scale = ext_scale(x);
    if (!x.sig || scale >= 0)
        return x;
    ext_denormal(x, (Extended){0});
    unsigned sign = x.high >> 15, lost = 0;
    u64 magnitude = round_integer(x.sig, -scale, sign, (fpu.control >> 10) & 3, &lost);
    if (lost)
        ext_inexact(x.sig, -scale, magnitude);
    return ext_normal(sign, magnitude, 0);
}
static Extended ext_square_root(Extended x) {
    if (ext_unsupported(x))
        return ext_invalid();
    if (ext_nan(x)) {
        if (ext_snan(x))
            fpu.status |= FpInvalid;
        x.sig |= EXT_QUIET;
        return x;
    }
    if (!x.sig)
        return x;
    if (x.high >> 15)
        return ext_invalid();
    if (x.high == ExtInf)
        return x;
    ext_denormal(x, (Extended){0});
    int top = highest(x.sig);
    int exponent = top + ext_scale(x);
    int odd = exponent & 1;
    Magnitude v = (Magnitude)x.sig << (126 + odd - top), remainder;
    Magnitude root = integer_root(v, 63, &remainder);
    // For an integral radicand the root cannot be exactly r+0.5:
    // (r+0.5)^2 = r^2+r+0.25. Preserve both guard and sticky bits.
    Magnitude result = (root << 2) | ((remainder > root) << 1) | !!remainder;
    return ext_pack(0, result, (exponent - odd) / 2 - 65);
}
static Extended ext_binary(unsigned op, Extended a, Extended b) {
    if (ext_unsupported(a) || ext_unsupported(b))
        return ext_invalid();
    if (ext_nan(a) || ext_nan(b)) {
        int sa = ext_snan(a), sb = ext_snan(b);
        if (sa || sb)
            fpu.status |= FpInvalid;
        // Prefer a quiet NaN. Among two of the same kind choose the larger
        // significand, then the positive sign for equal magnitudes.
        int greater = a.sig > b.sig || (a.sig == b.sig && a.high <= b.high);
        Extended result = ext_nan(a) && (!ext_nan(b) || (sa == sb ? greater : !sa)) ? a : b;
        result.sig |= EXT_QUIET;
        return result;
    }
    int ia = (a.high & ExtInf) == ExtInf, ib = (b.high & ExtInf) == ExtInf;
    unsigned sign = (a.high ^ b.high) >> 15;
    Extended infinity = {EXT_INTEGER, (sign << 15) | ExtInf};
    if (op == FpDiv && !b.sig) {
        if (!a.sig)
            return ext_invalid();
        if (!ia)
            fpu.status |= FpDivide;
        return infinity;
    }
    ext_denormal(a, b);
    if (op == FpAdd || op == FpSub) {
        if (op == FpSub)
            b.high ^= 0x8000;
        if (ia && ib && a.high != b.high)
            return ext_invalid();
        return ia ? a : ib ? b : ext_sum(a, b);
    }
    if (op == FpMul) {
        if (ia || ib)
            return !a.sig || !b.sig ? ext_invalid() : infinity;
        return ext_pack(sign, (Magnitude)a.sig * b.sig, ext_scale(a) + ext_scale(b));
    }
    if (op != FpDiv)
        fail("unsupported x87 operation", op);
    if (ia)
        return ib ? ext_invalid() : infinity;
    if (!a.sig || ib)
        return (Extended){0, sign << 15};
    unsigned la = highest(a.sig), lb = highest(b.sig);
    Magnitude r = a.sig << (63 - la), divisor = b.sig << (63 - lb), q = 0;
    for (unsigned i = 0; i <= 67; i++) {
        q = (q << 1) | (r >= divisor);
        if (r >= divisor)
            r -= divisor;
        r <<= 1;
    }
    return ext_pack(sign, q | !!r, ext_scale(a) - ext_scale(b) + (int)la - (int)lb - 67);
}
static unsigned ext_order(Extended a, Extended b, int quiet) {
    if (ext_unsupported(a) || ext_unsupported(b) || ext_nan(a) || ext_nan(b)) {
        if (!quiet || ext_unsupported(a) || ext_unsupported(b) || ext_snan(a) || ext_snan(b))
            fpu.status |= FpInvalid;
        return FpUnordered;
    }
    ext_denormal(a, b);
    if (!a.sig && !b.sig)
        return FpEqual;
    if ((a.high ^ b.high) & 0x8000)
        return a.high & 0x8000 ? FpLess : FpGreater;
    // A pseudo-denormal has the value of the same significand with exponent one.
    int ea = ext_scale(a), eb = ext_scale(b);
    if (ea == eb && a.sig == b.sig)
        return FpEqual;
    int less = ea == eb ? a.sig < b.sig : ea < eb;
    return less != (a.high >> 15) ? FpLess : FpGreater;
}
static void x87_compare(Extended a, Extended b, int quiet, int integer, unsigned pops) {
    unsigned order = ext_order(a, b, quiet);
    int unordered = order == FpUnordered;
    int less = order == FpLess || unordered, equal = order == FpEqual || unordered;
    if (integer) {
        overflow = negative = auxiliary = 0;
        parity = unordered;
        zero = equal;
        carry = less;
    } else
        fpu.status = (fpu.status & ~0x4500) | (equal << 14) | (unordered << 10) | (less << 8);
    while (pops--)
        x87_pop();
}
static void x87_math(unsigned ext, Extended src, unsigned dst, int pop) {
    Extended x = x87_read(x87_top());
    if (ext == 2 || ext == 3) {
        x87_compare(x, src, 0, 0, ext - 2);
        return;
    }
    unsigned op = ext == 0 ? FpAdd : ext == 1 ? FpMul : ext < 6 ? FpSub : FpDiv;
    // D8, DC and DE use the same operand order here. The latter two
    // write ST(i), which reverses the mnemonic for subtraction/division.
    int reverse = ext == 5 || ext == 7;
    x87_write(dst, reverse ? ext_binary(op, src, x) : ext_binary(op, x, src));
    if (pop)
        x87_pop();
}
static int x87_reg_math(unsigned op, unsigned byte, unsigned top, unsigned r) {
    unsigned ext = (byte >> 3) & 7;
    if (op == 0xd8 || ((op == 0xdc || op == 0xde) && ext != 2 && ext != 3))
        x87_math(ext, x87_read(r), op == 0xd8 ? top : r, op == 0xde);
    else if ((op == 0xda && byte == 0xe9) || (op == 0xde && byte == 0xd9))
        x87_compare(x87_read(top), x87_read(r), op == 0xda, 0, 2);
    else if (op == 0xdd && (ext == 4 || ext == 5))
        x87_compare(x87_read(top), x87_read(r), 1, 0, ext - 4);
    else if ((op == 0xdb || op == 0xdf) && (ext == 5 || ext == 6))
        x87_compare(x87_read(top), x87_read(r), ext == 5, 1, op == 0xdf);
    else if (op == 0xd9 && byte == 0xe4)
        x87_compare(x87_read(top), (Extended){0}, 0, 0, 0);
    else if ((op == 0xda || op == 0xdb) && ext < 4) {
        int condition = ext == 0 ? carry : ext == 1 ? zero : ext == 2 ? carry || zero : parity;
        if (!!condition != (op == 0xdb))
            x87_write(top, x87_read(r));
    } else
        return 0;
    return 1;
}
