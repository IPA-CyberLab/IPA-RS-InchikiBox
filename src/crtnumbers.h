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
    if (ch >= 0xff10 && ch <= 0xff19)
        return ch - 0xff10;
    return 36;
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
    while (c == 32 || (c >= 9 && c <= 13) || (width == 2 && c == 0x3000))
        c = crt_unit(text, width, ++i);
    int negative = c == '-';
    if (negative || c == '+')
        c = crt_unit(text, width, ++i);
    if ((!base || base == 16) && c == '0') {
        u32 marker = crt_unit(text, width, i + 1);
        if (marker == 'x' || marker == 'X') {
            i += 2;
            base = 16;
            c = crt_unit(text, width, i);
        }
    }
    if (!base)
        base = c == '0' ? 8 : 10;
    u64 mask = bits == 64 ? ~0ul : 0xffffffffu;
    // Legacy atoi/atol narrow the parsed signed 64-bit result.
    u64 scan_mask = simple && legacy ? ~0ul : mask;
    u64 maximum = sign ? (scan_mask >> 1) + (u64)negative : scan_mask;
    u64 cutoff = maximum / base, tail = maximum % base;
    u64 start = i, value = 0;
    int overflow = 0;
    for (;;) {
        unsigned d = number_digit(c);
        if (d >= base)
            break;
        // Saturate without signed arithmetic. An overflow must still
        // consume the rest of the digit sequence to position *endptr.
        if (value > cutoff || (value == cutoff && d > tail))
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
        if (!sign && !(legacy && bits == 32))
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
