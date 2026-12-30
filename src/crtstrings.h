// Scan guest code units, not host chars or wchar_t. Never inspect the
// next page after a terminator, nor hold two view grants at once.
#include "crtbytecompare.h"
enum {
    CrtCount,
    CrtLimitedCount,
    CrtCompare,
    CrtLimitedCompare,
    CrtCopy,
    CrtPaddedCopy,
    CrtAppend,
    CrtLimitedAppend,
    CrtFirst,
    CrtLast,
    CrtSpan,
    CrtReject,
    CrtMember,
    CrtSubstring
};
static u32 crt_unit(u64 base, unsigned width, u64 index) {
    if (index >= CrtScanBytes / width || base > ~0ul - index * width)
        fail("CRT string scan limit", base);
    return load(base + width * index, width);
}
static u64 crt_length(u64 start, unsigned width, u64 limit) {
    u64 n = 0;
    while (n < limit && crt_unit(start, width, n))
        n++;
    return n;
}
static int crt_compare(u64 left, u64 right, unsigned width, u64 limit, int binary, int difference) {
    for (u64 i = 0; i < limit; i++) {
        u32 a = crt_unit(left, width, i);
        u32 b = crt_unit(right, width, i);
        if (a != b) {
            if (difference && width == 1)
                return crt_arm_difference(left, right, limit, i, a, b);
            return difference ? (int)a - (int)b : a < b ? -1 : 1;
        }
        if (!binary && !a)
            break;
    }
    return 0;
}
static u64 crt_char(u64 text, u32 ch, unsigned width, u64 limit, int binary, int last) {
    u64 found = 0;
    ch &= width == 2 ? 65535 : 255;
    for (u64 i = 0; i < limit; i++) {
        u32 c = crt_unit(text, width, i);
        if (c == ch) {
            found = text + width * i;
            if (!last)
                break;
        }
        if (!binary && !c)
            break;
    }
    return found;
}
// Reuse process-private scratch only during a nonblocking import. No
// subsequent call can observe old bits or table entries.
static u64 crt_members(u64 text, u64 set, unsigned width, unsigned op) {
    static u8 membership[65536 / 8];
    memset(membership, 0, width == 1 ? 256 / 8 : sizeof membership);
    for (unsigned i = 0;; i++) {
        u32 c = crt_unit(set, width, i);
        if (!c)
            break;
        membership[c / 8] |= 1u << (c % 8);
    }
    for (unsigned i = 0;; i++) {
        u32 c = crt_unit(text, width, i);
        int present = (membership[c / 8] >> (c % 8)) & 1;
        if (!c || present != (op == CrtSpan)) {
            if (op == CrtMember)
                return c ? text + width * i : 0;
            return i;
        }
    }
}
// Linear prefix search bounds repeated-prefix inputs as well as output.
// Save a stable pattern before indexing it, including on mapped views.
static u64 crt_substring(u64 text, u64 pattern, unsigned width) {
    u16 *units = text_work->pattern.units, *prefix = text_work->pattern.prefix;
    unsigned n = 0, matched = 0;
    for (;;) {
        u32 c = crt_unit(pattern, width, n);
        if (!c)
            break;
        if (n == CrtPatternLimit)
            fail("CRT substring pattern limit", n);
        while (matched && units[matched] != c)
            matched = prefix[matched - 1];
        if (n && units[matched] == c)
            matched++;
        prefix[n] = matched;
        units[n++] = c;
    }
    if (!n)
        return text;
    matched = 0;
    for (unsigned i = 0;; i++) {
        u32 c = crt_unit(text, width, i);
        if (!c)
            return 0;
        while (matched && units[matched] != c)
            matched = prefix[matched - 1];
        if (units[matched] == c && ++matched == n)
            return text + width * (i + 1 - n);
    }
}
static u64 crt_copy_units(u64 dst, u64 src, unsigned width, unsigned op, u64 limit) {
    int padded = op == CrtPaddedCopy;
    if (padded && limit > CrtScanBytes / width)
        fail("CRT padding limit", limit);
    u64 start = op == CrtAppend || op == CrtLimitedAppend ? crt_length(dst, width, ~0ul) : 0;
    u64 n = crt_length(src, width, limit);
    u64 total = padded ? limit : n + 1;
    if (dst > ~0ul - (start + total) * width)
        fail("CRT copy address overflow", dst);
    u64 target = dst + start * width;
    if (total)
        io_buffer(target, total * width, W);
    if (n)
        crt_transfer(Apimemcpy, target, src, n * width);
    if (n < total)
        crt_transfer(Apimemset, target + n * width, 0, (total - n) * width);
    return dst;
}
static u64 crt_string_api(unsigned id, const u64 *a) {
    unsigned width, op;
    switch (id) {
    case Apimemcmp:
        return (u32)crt_compare(a[0], a[1], 1, a[2], 1, 0);
    case Apimemchr:
        return crt_char(a[0], a[1], 1, a[2], 1, 0);
#define CRT_PAIR(narrow, wide, count, kind)                                                        \
    case Api##narrow:                                                                              \
    case Api##wide:                                                                                \
        width = id == Api##narrow ? 1 : 2;                                                         \
        op = Crt##kind;                                                                            \
        break;
#include "crtstrings.def"
#undef CRT_PAIR
    default:
        fail("unsupported CRT string function", id);
    }
    u64 left = a[0], right = op == CrtCount ? 0 : a[1];
    switch (op) {
    case CrtCount:
    case CrtLimitedCount:
        return crt_length(left, width, op == CrtCount ? ~0ul : right);
    case CrtCompare:
    case CrtLimitedCompare:
        // Both CRTs return the unsigned UTF-16 code unit difference
        // for wcsncmp. Only the ARM64 byte form has a separate rule.
        return (u32)crt_compare(left, right, width, op == CrtCompare ? ~0ul : a[2], 0,
                                (arm || width == 2) && op == CrtLimitedCompare);
    case CrtFirst:
    case CrtLast:
        return crt_char(left, right, width, ~0ul, 0, op == CrtLast);
    case CrtSpan:
    case CrtReject:
    case CrtMember:
        return crt_members(left, right, width, op);
    case CrtSubstring:
        return crt_substring(left, right, width);
    default:
        return crt_copy_units(left, right, width, op,
                              op == CrtPaddedCopy || op == CrtLimitedAppend ? a[2] : ~0ul);
    }
}
