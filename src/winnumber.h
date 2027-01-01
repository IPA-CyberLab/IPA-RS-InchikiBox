// PropertyType values come from the published Windows.Foundation ABI.
// Type identifiers are independent of both the call slot and CPU encoding.
enum {
    PvEmpty,
    PvByte,
    PvI16,
    PvU16,
    PvI32,
    PvU32,
    PvI64,
    PvU64,
    PvSingle,
    PvDouble,
    PvChar,
    PvBoolean,
    PvString,
    PvInspectable,
    PvDate,
    PvSpan,
    PvGuid,
    PvPoint,
    PvSize,
    PvRect,
    PvArray = 1024,
    PvOverflow = 0x8002000au,
    PvMismatch = 0x80028ca0u
};
static const u8 pv_width[] = {0, 1, 2, 2, 4, 4, 8, 8, 4, 8, 2, 1, 8, 8, 8, 8, 16, 8, 8, 16};
static int pv_numeric(unsigned type) {
    return type >= PvByte && type <= PvDouble;
}
static int pv_unsigned(unsigned type) {
    return type == PvByte || type == PvU16 || type == PvU32 || type == PvU64;
}
// Use unsigned magnitude throughout, including the most negative Int64.
// The caller provides a destination of the target width. Write only on success.
static u32 pv_number(unsigned type, unsigned want, const u8 *src, u8 *dst) {
    if (!pv_numeric(type) || !pv_numeric(want))
        return PvMismatch;
    unsigned from = pv_width[type], to = pv_width[want];
    u64 value = decode(src, from);
    if (type == want) {
        encode(dst, to, value);
        return 0;
    }
    if (type < PvSingle && want < PvSingle) {
        int neg = !pv_unsigned(type) && (value >> (8 * from - 1));
        u64 magnitude = neg ? (-value & (~0ul >> (64 - 8 * from))) : value;
        u64 top = 1ul << (8 * to - 1);
        u64 bound = pv_unsigned(want) ? (neg ? 0 : 2 * top - 1) : top - !neg;
        if (magnitude > bound)
            return PvOverflow;
        value = neg ? -magnitude : magnitude;
    } else {
        // Do not let flags from earlier guest instructions affect conversion
        // errors. Keep the guest's saved FP state independent of this helper.
        FloatState saved = fpu;
        fpu = (FloatState)INITIAL_FLOAT_STATE;
        u64 original = value;
        if (type < PvSingle)
            value = fp_from_integer(to, from, pv_unsigned(type), value);
        else if (want < PvSingle)
            value = fp_to_integer(from, to, pv_unsigned(want), value, TowardZero);
        else if (fp_nan(format(from), unpack_fp(format(from), value))) {
            fpu = saved;
            return PvOverflow;
        } else
            value = fp_convert(from, to, value);
        // Property getters require exact conversion, including fractional
        // inputs and low bits lost when an integer is rounded to a float.
        unsigned errors = FpInvalid | FpOverflow | FpInexact;
        int invalid = arm ? (fpu.fpsr & (1u | ((errors & 60u) >> 1))) : (fpu.mxcsr & errors);
        // On Windows ARM64 a saturating conversion can round-trip
        // exactly at the upper end of the integer range. Use the PE's
        // arithmetic for both steps, irrespective of the host ISA.
        if (arm && invalid && type < PvSingle)
            invalid = fp_to_integer(to, from, pv_unsigned(type), value, TowardZero) != original;
        else if (arm && invalid && want < PvSingle) {
            u64 back = fp_from_integer(from, to, pv_unsigned(want), value);
            invalid = fp_compare(from, original, back, 0) != FpEqual;
        }
        fpu = saved;
        if (invalid)
            return PvOverflow;
    }
    encode(dst, to, value);
    return 0;
}
