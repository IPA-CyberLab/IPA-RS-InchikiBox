// Counted NT strings. The length fields are byte counts even for WCHAR.
// Decode the guest's 16-byte descriptor explicitly and leave its padding
// untouched. Native routines return NTSTATUS without setting LastError.
#include "nterrors.h"
enum {
    RtlOverflow = 0x80000005u,
    RtlTooSmall = 0xc0000023u,
    RtlNoMemory = 0xc0000017u,
    RtlSomeNotMapped = 0x107,
    RtlParameter4 = 0xc00000f2u,
    RtlParameter5 = 0xc00000f3u
};
typedef struct {
    unsigned length, capacity;
    u64 data;
} Counted;
static Counted rtl_string(u64 descriptor) {
    const u8 *p = access_at(descriptor, 16, R);
    return (Counted){decode(p, 2), decode(p + 2, 2), decode(p + 8, 8)};
}
static void rtl_initialize(u64 descriptor, unsigned length, unsigned capacity, u64 data) {
    u8 *p = access_at(descriptor, 16, W);
    encode(p, 2, length);
    encode(p + 2, 2, capacity);
    encode(p + 8, 8, data);
}
static const u8 *rtl_input(Counted s, int wide) {
    if (s.length > s.capacity || (wide && (s.length & 1)))
        fail("invalid counted string length", s.length);
    return s.length ? access_at(s.data, s.length, R) : 0;
}
static unsigned rtl_length(u64 string, unsigned width) {
    unsigned n = 0;
    if (string)
        while (n < 65536 - 2 * width && load(string + n, width))
            n += width;
    return n;
}
static u16 rtl_case(u16 c, int lower) {
    if (lower) {
        if ((c >= 'A' && c <= 'Z') || (c >= 0xff21 && c <= 0xff3a))
            return c + 32;
    } else if ((c >= 'a' && c <= 'z') || (c >= 0xff41 && c <= 0xff5a))
        return c - 32;
    // No locale or host libc case tables. Reject unimplemented case
    // mappings instead of claiming a caseless match for arbitrary text.
    if (c < 128 || (c >= 0x3000 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff) ||
        (c >= 0xd800 && c <= 0xdfff) || (c >= 0xf900 && c <= 0xfaff) ||
        (c >= 0xff01 && c <= 0xff9f))
        return c;
    fail("unsupported NT Unicode case mapping", c);
}
static u8 rtl_upper_byte(u8 c) {
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}
static u32 rtl_compare(unsigned id, u64 first, u64 second, int fold) {
    int wide = id != ApiRtlCompareString && id != ApiRtlEqualString;
    int equal = id == ApiRtlEqualUnicodeString || id == ApiRtlEqualString;
    int prefix = id == ApiRtlPrefixUnicodeString;
    Counted a = rtl_string(first), b = rtl_string(second);
    if ((equal && a.length != b.length) || (prefix && a.length > b.length))
        return 0;
    const u8 *p = rtl_input(a, wide), *q = rtl_input(b, wide);
    unsigned end = a.length < b.length ? a.length : b.length;
    unsigned width = wide ? 2 : 1;
    for (unsigned i = 0; i < end; i += width) {
        unsigned x = decode(p + i, width), y = decode(q + i, width);
        if (x != y && fold) {
            x = wide ? rtl_case(x, 0) : rtl_upper_byte(x);
            y = wide ? rtl_case(y, 0) : rtl_upper_byte(y);
        }
        if (x != y)
            return equal || prefix ? 0 : x - y;
    }
    return equal || prefix ? 1 : a.length / width - b.length / width;
}
static u32 rtl_copy(int wide, u64 dest, u64 src) {
    Counted d = rtl_string(dest);
    if (!src) {
        save(dest, 2, 0);
        return 0;
    }
    Counted s = rtl_string(src);
    const u8 *input = rtl_input(s, wide);
    unsigned n = s.length < d.capacity ? s.length : d.capacity;
    if (n)
        memmove(access_at(d.data, n, W), input, n);
    if (wide && n + 2 <= d.capacity)
        save(d.data + n, 2, 0);
    save(dest, 2, n);
    return 0;
}
static u32 rtl_append(u64 dest, u64 src, int counted) {
    Counted d = rtl_string(dest);
    Counted s;
    if (counted)
        s = rtl_string(src);
    else {
        unsigned bytes = rtl_length(src, 2);
        s = (Counted){bytes, bytes, src};
    }
    if (!s.length)
        return 0;
    if ((d.length | s.length) & 1)
        return NtBadParameter;
    unsigned n = d.length + s.length;
    if (n > d.capacity)
        return RtlTooSmall;
    const u8 *input = rtl_input(s, 1);
    u8 *p = access_at(d.data, n, W);
    memmove(p + d.length, input, s.length);
    if (n + 2 <= d.capacity)
        save(d.data + n, 2, 0);
    save(dest, 2, n);
    return 0;
}
static int rtl_radix(unsigned base) {
    return !base || base == 2 || base == 8 || base == 10 || base == 16;
}
static u32 rtl_parse(u64 string, int wide, u32 base, u64 result) {
    if (!result || !string)
        return NtBadParameter;
    if (wide)
        save(result, 4, 0);
    if (!rtl_radix(base))
        return NtBadParameter;
    unsigned width = wide ? 2 : 1;
    Counted s = wide ? rtl_string(string) : (Counted){rtl_length(string, 1), 65535, string};
    if (wide && (!s.length || (s.length & 1) || s.length > s.capacity))
        return NtBadParameter;
    const u8 *p = rtl_input(s, wide);
    unsigned start = 0, end = s.length;
    while (start < end && decode(p + start, width) <= 32)
        start += width;
    int negative = 0;
    if (start < end) {
        unsigned c = decode(p + start, width);
        negative = c == '-';
        if (negative || c == '+')
            start += width;
    }
    if (!base) {
        base = 10;
        if (end - start >= width * 2 && decode(p + start, width) == '0') {
            unsigned code = decode(p + start + width, width);
            if (code == 'x' || code == 'b' || code == 'o') {
                base = code == 'x' ? 16 : code == 'b' ? 2 : 8;
                start += width * 2;
            }
        }
    }
    u32 value = 0;
    for (unsigned i = start; i < end; i += width) {
        unsigned c = decode(p + i, width);
        unsigned digit = c >= '0' && c <= '9'   ? c - '0'
                         : c >= 'a' && c <= 'f' ? c - 'a' + 10
                         : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                : 16;
        if (digit >= base)
            break;
        value = value * base + digit;
    }
    save(result, 4, negative ? 0u - value : value);
    return 0;
}
static u32 rtl_format(u32 value, u32 base, u64 dest) {
    if (!rtl_radix(base))
        return NtBadParameter;
    if (!base)
        base = 10;
    u8 digits[32];
    unsigned n = 0;
    do {
        digits[n++] = "0123456789ABCDEF"[value % base];
        value /= base;
    } while (value);
    Counted d = rtl_string(dest);
    if (d.capacity < 2 * (n + 1))
        return RtlOverflow;
    u8 *p = access_at(d.data, 2 * (n + 1), W);
    for (unsigned j = 0; j < n; j++)
        encode(p + 2 * j, 2, digits[n - 1 - j]);
    encode(p + n * 2, 2, 0);
    save(dest, 2, n * 2);
    return 0;
}
#include "rtlconvert.h"
static u64 rtl_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiUserInitUnicode:
        init_string(a[0], a[1]);
        return 0;
    case ApiRtlInitAnsiString:
    case ApiRtlInitString: {
        unsigned n = rtl_length(a[1], 1);
        rtl_initialize(a[0], n, a[1] ? n + 1 : 0, a[1]);
        return 0;
    }
    case ApiRtlCopyString:
    case ApiRtlCopyUnicodeString:
        return rtl_copy(id == ApiRtlCopyUnicodeString, a[0], a[1]);
    case ApiRtlAppendUnicodeStringToString:
    case ApiRtlAppendUnicodeToString:
        return rtl_append(a[0], a[1], id == ApiRtlAppendUnicodeStringToString);
    case ApiRtlEqualString:
    case ApiRtlEqualUnicodeString:
    case ApiRtlPrefixUnicodeString:
    case ApiRtlCompareString:
    case ApiRtlCompareUnicodeString:
        return rtl_compare(id, a[0], a[1], (u8)a[2]);
    case ApiRtlUpcaseUnicodeChar:
    case ApiRtlDowncaseUnicodeChar:
        return rtl_case(a[0], id == ApiRtlDowncaseUnicodeChar);
    case ApiRtlUpperChar:
        return rtl_upper_byte(a[0]);
    case ApiRtlUnicodeStringToInteger:
    case ApiRtlCharToInteger:
        return rtl_parse(a[0], id == ApiRtlUnicodeStringToInteger, a[1], a[2]);
    case ApiRtlIntegerToUnicodeString:
        return rtl_format(a[0], a[1], a[2]);
    case ApiRtlAnsiStringToUnicodeString:
    case ApiRtlUnicodeStringToAnsiString:
        return rtl_ansi(a[0], a[1], (u8)a[2], id == ApiRtlAnsiStringToUnicodeString);
    case ApiRtlFreeAnsiString:
    case ApiRtlFreeUnicodeString:
        rtl_release(a[0], id == ApiRtlFreeUnicodeString);
        return 0;
    case ApiRtlUpcaseUnicodeString:
    case ApiRtlDowncaseUnicodeString:
        return rtl_change_case(a[0], a[1], (u8)a[2], id == ApiRtlDowncaseUnicodeString);
    case ApiRtlUnicodeToUTF8N:
    case ApiRtlUTF8ToUnicodeN:
        return rtl_utf(id == ApiRtlUnicodeToUTF8N, a);
    default:
        fail("unsupported NT text routine", id);
    }
}
