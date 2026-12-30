// All conversions see LLP64 integers and explicit guest code units.
// CRT invalid-parameter callbacks are guest functions (Win64, 5 arguments).
static u64 invalid_handler;
static void crt_notify_invalid(int legacy, u32 reason) {
    if (legacy)
        fail("invalid legacy CRT argument", reason);
    u64 handler = threads[running].invalid_handler;
    if (!handler)
        handler = invalid_handler;
    if (!handler)
        fail("UCRT invalid parameter without a handler", reason);
    access_at(handler, arm ? 4 : 1, X);
    call_guest5(handler, 0, 0, 0, 0, 0);
}
static u32 crt_bad_argument(int legacy, u32 reason) {
    if (!legacy)
        universal_error(reason);
    crt_notify_invalid(legacy, reason);
    return reason;
}
static unsigned number_digit(u32 ch) {
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    if (ch >= 'A' && ch <= 'Z')
        return ch - 'A' + 10;
    if (ch >= 'a' && ch <= 'z')
        return ch - 'a' + 10;
    // Accepted decimal blocks in the two Win64 wcstoul probes.
    // Do not infer them from the host locale or from iswdigit.
    if (ch >= 0x660) {
        static const u16 zeros[] = {0x0660, 0x06f0, 0x0966, 0x09e6, 0x0a66, 0x0ae6,
                                    0x0b66, 0x0c66, 0x0ce6, 0x0d66, 0x0e50, 0x0ed0,
                                    0x0f20, 0x1040, 0x17e0, 0x1810, 0xff10};
        for (unsigned i = 0; i < sizeof zeros / sizeof *zeros; i++)
            if (ch - zeros[i] < 10)
                return ch - zeros[i];
    }
    return 36;
}
static int numeric_space(u32 c, unsigned width, int legacy) {
    if (c == 32 || (c >= 9 && c <= 13))
        return 1;
    return width == 2 && ((!legacy && c == 0x85) || c == 0xa0 || c == 0x1680 || c == 0x180e ||
                          (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 ||
                          c == 0x202f || c == 0x205f || c == 0x3000);
}
static u64 parse_number(const u64 *a, int legacy, unsigned width, unsigned bits, int sign,
                        int simple) {
    u64 text = a[0], end = simple ? 0 : a[1];
    unsigned base = simple ? 10 : (u32)a[2];
    if (end)
        save(end, 8, text);
    // Legacy 32-bit conversions clear errno on entry. The 64-bit
    // conversions preserve the previous value on success.
    if (legacy && bits == 32)
        crt_error(0);
    if (base == 1 || base > 36) {
        // strtol checks the radix before publishing its new errno.
        crt_notify_invalid(legacy, 22);
        return universal_error(22);
    }
    if (!text) {
        crt_bad_argument(legacy, 22);
        return 0;
    }
    u64 i = 0;
    u32 c = crt_unit(text, width, i);
    while (numeric_space(c, width, legacy))
        c = crt_unit(text, width, ++i);
    int negative = c == '-';
    if (negative || c == '+')
        c = crt_unit(text, width, ++i);
    if ((!base || base == 16) && number_digit(c) == 0) {
        u32 marker = crt_unit(text, width, i + 1);
        if (marker == 'x' || marker == 'X') {
            i += 2;
            base = 16;
            c = crt_unit(text, width, i);
        }
    }
    if (!base)
        base = number_digit(c) == 0 ? 8 : 10;
    u64 mask = bits == 64 ? ~0ul : 0xffffffffu;
    // Legacy 32-bit atoi/atol use the low word even beyond the
    // signed 64-bit range. Keep all arithmetic unsigned.
    int wrap = legacy && simple && bits == 32;
    u64 maximum = sign ? (mask >> 1) + (u64)negative : mask;
    u64 cutoff = maximum / base, tail = maximum % base;
    u64 start = i, value = 0;
    int overflow = 0;
    for (;;) {
        unsigned d = number_digit(c);
        if (d >= base)
            break;
        // Saturate without signed arithmetic. An overflow must still
        // consume the rest of the digit sequence to position *endptr.
        if (!wrap && (value > cutoff || (value == cutoff && d > tail)))
            overflow = 1;
        if (!overflow)
            value = value * base + d;
        c = crt_unit(text, width, ++i);
    }
    if (end && start != i)
        save(end, 8, text + i * width);
    if (overflow) {
        if (legacy)
            crt_error(34);
        else
            universal_error(34);
        value = maximum;
        if (!sign && !legacy)
            return value;
    }
    return (negative ? 0ul - value : value) & mask;
}
static u64 write_number(const u64 *a, int legacy, unsigned width, unsigned bits, int sign,
                        int bounded) {
    u64 mask = bits == 64 ? ~0ul : 0xffffffffu;
    u64 raw = a[0] & mask, buffer = a[1], size = bounded ? a[2] : ~0ul;
    unsigned base = (u32)a[bounded ? 3 : 2];
    if (!buffer || !size || base < 2 || base > 36) {
        if (bounded && buffer && size)
            save(buffer, width, 0);
        crt_bad_argument(legacy, 22);
        return bounded ? 22 : 0;
    }
    int negative = sign && base == 10 && (raw >> (bits - 1));
    if (negative)
        raw = (0ul - raw) & mask;
    u8 reversed[65];
    unsigned n = 0;
    do {
        unsigned d = raw % base;
        reversed[n++] = d < 10 ? '0' + d : 'a' + d - 10;
        raw /= base;
    } while (raw);
    if (negative)
        reversed[n++] = '-';
    if (size <= n) {
        save(buffer, width, 0);
        return crt_bad_argument(legacy, 34);
    }
    u8 *out = access_at(buffer, (n + 1) * width, W);
    for (unsigned i = 0; i < n; i++)
        encode(out + i * width, width, reversed[n - 1 - i]);
    encode(out + n * width, width, 0);
    return bounded ? 0 : buffer;
}
static u64 number_api(unsigned id, const u64 *a) {
    switch (id) {
    case Api_set_invalid_parameter_handler:
    case Api_get_invalid_parameter_handler:
    case Api_set_thread_local_invalid_parameter_handler:
    case Api_get_thread_local_invalid_parameter_handler: {
        int local = id == Api_set_thread_local_invalid_parameter_handler ||
                    id == Api_get_thread_local_invalid_parameter_handler;
        u64 *slot = local ? &threads[running].invalid_handler : &invalid_handler;
        u64 previous = *slot;
        if (services[id].arity) {
            if (a[0])
                access_at(a[0], arm ? 4 : 1, X);
            *slot = a[0];
        }
        return previous;
    }
#define MATCH_Modern(name) case Api##name:
#define MATCH_Both(name) MATCH_Modern(name) case ApiOld##name:
#define NUMBER_CASE(kind, name, count, width, bits, sign, mode)                                    \
    MATCH_##kind(name) if (mode) return write_number(a, services[id].module == Msvcrt, width,      \
                                                     bits, sign, mode == 2);                       \
    return parse_number(a, services[id].module == Msvcrt, width, bits, sign, count == 1);
#define CRT_NUM(kind, narrow, wide, count, bits, sign, mode)                                       \
    NUMBER_CASE(kind, narrow, count, 1, bits, sign, mode)                                          \
    NUMBER_CASE(kind, wide, count, 2, bits, sign, mode)
#include "crtnumbers.def"
#undef CRT_NUM
#undef NUMBER_CASE
#undef MATCH_Both
#undef MATCH_Modern
    default:
        fail("unimplemented CRT conversion", id);
    }
}
