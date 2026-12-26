// Binary32/binary64 AdvSIMD. Calculate into a private vector before writing
// the destination, as it may also be the accumulator or either input.
static int neon_arithmetic(u32 op, unsigned d, unsigned n, unsigned m, unsigned width,
                           unsigned bytes) {
    unsigned operation;
    int pair = 0, compare = 0, fused = 0, absolute = 0;
    u32 key = op & 0xbfa0fc00;
    switch (key) {
    case 0x2e20d400:
    case 0x2e20f400:
    case 0x2ea0f400:
    case 0x2e20c400:
    case 0x2ea0c400:
        pair = 1;
        key ^= 1u << 29;
    }
    switch (key) {
    case 0x0e20d400:
        operation = FpAdd;
        break;
    case 0x0ea0d400:
        operation = FpSub;
        break;
    case 0x2ea0d400:
        operation = FpSub;
        absolute = 1;
        break;
    case 0x2e20dc00:
        operation = FpMul;
        break;
    case 0x2e20fc00:
        operation = FpDiv;
        break;
    case 0x0e20f400:
        operation = FpMax;
        break;
    case 0x0ea0f400:
        operation = FpMin;
        break;
    case 0x0e20c400:
        operation = FpMaxNumber;
        break;
    case 0x0ea0c400:
        operation = FpMinNumber;
        break;
    case 0x0e20cc00:
    case 0x0ea0cc00:
        fused = 1;
        operation = !!(op & (1u << 23));
        break;
    case 0x0e20e400:
        compare = 1;
        operation = 0;
        break;
    case 0x2e20e400:
    case 0x2e20ec00:
    case 0x2ea0e400:
    case 0x2ea0ec00:
        absolute = !!(op & (1u << 11));
        compare = 1;
        operation = op & (1u << 23) ? 1 : 2; // GT, GE
        break;
    default:
        return 0;
    }
    u8 value[16] = {0};
    u64 sign = format(width)->sign;
    for (unsigned i = 0; i < bytes; i += width) {
        const u8 *left = vectors[n] + i, *right = vectors[m] + i;
        if (pair) {
            left = vectors[i < bytes / 2 ? n : m] + (2 * i) % bytes;
            right = left + width;
        }
        u64 a = decode(left, width), b = decode(right, width), result;
        if (fused)
            result = fp_fused(width, operation ? a ^ sign : a, b, decode(vectors[d] + i, width));
        else if (compare) {
            if (absolute) {
                a &= ~sign;
                b &= ~sign;
            }
            unsigned order = fp_compare(width, a, b, operation != 0);
            result =
                -(u64)(operation == 0 ? order == FpEqual
                                      : order == FpGreater || (operation == 2 && order == FpEqual));
        } else {
            result = fp_binary(operation, width, a, b);
            if (absolute)
                result &= ~sign;
        }
        encode(value + i, width, result);
    }
    move_vector(vectors[d], value, 16);
    return 1;
}
static int neon_float(u32 op, unsigned d, unsigned n, unsigned m) {
    unsigned q = (op >> 30) & 1, bytes = q ? 16 : 8;
    if ((op & 0x9ff8fc00) == 0x0f00f400) {
        unsigned width = op & (1u << 29) ? 8 : 4;
        if (width == 8 && !q)
            return 0;
        unsigned imm = ((op >> 11) & 224) | n;
        u64 bits = fp_immediate(width, imm);
        for (unsigned i = 0; i < bytes; i += width)
            encode(vectors[d] + i, width, bits);
        if (!q)
            encode(vectors[d] + 8, 8, 0);
        return 1;
    }
    if ((op & 0xbffffc00) == 0x0e617800) { // FCVTL, FCVTL2
        const u8 *p = vectors[n] + q * 8;
        u64 low = fp_convert(4, 8, decode(p, 4));
        u64 high = fp_convert(4, 8, decode(p + 4, 4));
        encode(vectors[d], 8, low);
        encode(vectors[d] + 8, 8, high);
        return 1;
    }
    if ((op & 0xbffffc00) == 0x0e616800) { // FCVTN, FCVTN2
        u64 low = fp_convert(8, 4, decode(vectors[n], 8));
        u64 high = fp_convert(8, 4, decode(vectors[n] + 8, 8));
        encode(vectors[d] + q * 8, 8, low | (high << 32));
        if (!q)
            encode(vectors[d] + 8, 8, 0);
        return 1;
    }
    unsigned width = op & (1u << 22) ? 8 : 4;
    if ((op & 0xffbffc00) == 0x7e30d800) { // FADDP scalar
        u64 low = decode(vectors[n], width), high = decode(vectors[n] + width, width);
        scalar_write(d, width, fp_binary(FpAdd, width, low, high));
        return 1;
    }
    if (width == 8 && !q)
        return 0;
    if ((op & 0x9f20c400) == 0x0e20c400)
        return neon_arithmetic(op, d, n, m, width, bytes);
    if ((op & 0x9f3e8400) != 0x0e208000)
        return 0;
    u8 value[16] = {0};
    u32 key = op & 0xbfbffc00;
    u64 sign = format(width)->sign;
    int u = !!(op & (1 << 29));
    for (unsigned i = 0; i < bytes; i += width) {
        u64 a = decode(vectors[n] + i, width), r;
        unsigned mode;
        switch (key) {
        case 0x0ea0f800:
            r = a & ~sign;
            break;
        case 0x2ea0f800:
            r = a ^ sign;
            break;
        case 0x2ea1f800:
            r = fp_sqrt(width, a);
            break;
        case 0x0e21d800:
        case 0x2e21d800:
            r = fp_from_integer(width, width, u, a);
            break;
        case 0x0e21a800:
        case 0x2e21a800:
            mode = NearestEven;
            goto integer;
        case 0x0ea1a800:
        case 0x2ea1a800:
            mode = RoundUp;
            goto integer;
        case 0x0e21b800:
        case 0x2e21b800:
            mode = RoundDown;
            goto integer;
        case 0x0ea1b800:
        case 0x2ea1b800:
            mode = TowardZero;
            goto integer;
        case 0x0e21c800:
        case 0x2e21c800:
            mode = NearestAway;
        integer:
            r = fp_to_integer(width, width, u, a, mode);
            break;
        case 0x0e218800:
            mode = NearestEven;
            goto integral;
        case 0x0ea18800:
            mode = RoundUp;
            goto integral;
        case 0x0e219800:
            mode = RoundDown;
            goto integral;
        case 0x0ea19800:
            mode = TowardZero;
            goto integral;
        case 0x2e218800:
            mode = NearestAway;
            goto integral;
        case 0x2e219800:
        case 0x2ea19800:
            mode = fp_rounding();
        integral:
            r = fp_integral(width, a, mode, key == 0x2e219800);
            break;
        case 0x0ea0d800:
        case 0x2ea0c800:
        case 0x0ea0c800:
        case 0x2ea0d800:
        case 0x0ea0e800: {
            unsigned order = fp_compare(width, a, 0, key != 0x0ea0d800);
            int equal = order == FpEqual, less = order == FpLess, greater = order == FpGreater;
            r = -(u64)(key == 0x0ea0d800   ? equal
                       : key == 0x2ea0c800 ? greater || equal
                       : key == 0x0ea0c800 ? greater
                       : key == 0x2ea0d800 ? less || equal
                                           : less);
            break;
        }
        default:
            return 0;
        }
        encode(value + i, width, r);
    }
    move_vector(vectors[d], value, 16);
    return 1;
}
