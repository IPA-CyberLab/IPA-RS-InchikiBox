// Single-unit casing for ordinal comparison and the subset of Japanese
// LCMapString supported here. Do not apply normalization or a sort weight.
static int nls_case(u16 ch, int lower) {
    unsigned c = ch;
    if (lower) {
        if ((c >= 'A' && c <= 'Z') || (c >= 0xff21 && c <= 0xff3a) ||
            (c >= 0xc0 && c <= 0xde && c != 0xd7) || (c >= 0x391 && c <= 0x3ab && c != 0x3a2) ||
            (c >= 0x410 && c <= 0x42f))
            return c + 32;
        if (c == 0x401)
            return 0x451;
        if (c == 0x178)
            return 0xff;
    } else {
        if ((c >= 'a' && c <= 'z') || (c >= 0xff41 && c <= 0xff5a) ||
            (c >= 0xe0 && c <= 0xfe && c != 0xf7) || (c >= 0x3b1 && c <= 0x3cb && c != 0x3c2) ||
            (c >= 0x430 && c <= 0x44f))
            return c - 32;
        if (c == 0x451)
            return 0x401;
        if (c == 0xff)
            return 0x178;
    }
    if (c <= 0xff || c == 0x130 || c == 0x131 || c == 0x178 || c == 0x1e9e ||
        (c >= 0x300 && c <= 0x36f) || (c >= 0x391 && c <= 0x3ab) || (c >= 0x3b1 && c <= 0x3cb) ||
        c == 0x401 || c == 0x451 || (c >= 0x410 && c <= 0x44f) || (c >= 0x2000 && c <= 0x20ff) ||
        (c >= 0x3000 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff) ||
        (c >= 0xd800 && c <= 0xfaff) || (c >= 0xfe00 && c <= 0xfe0f) || c >= 0xff00)
        return c;
    return -1;
}
// Resolve negative lengths without touching anything beyond the first
// terminator. Explicit lengths retain embedded NULs.
static unsigned nls_length(u64 p, int n, unsigned width, int count_nul) {
    unsigned len;
    if (n < 0) {
        len = 0;
        while (len < ConversionLimit && load(p + len * width, width))
            len++;
        if (len == ConversionLimit)
            fail("unterminated NLS string", p);
        len += count_nul;
    } else
        len = n;
    if (len > ConversionLimit)
        fail("NLS input quota", len);
    return len;
}
static int ordinal_unit(const u8 *in, unsigned i, int fold) {
    u16 c = decode(in + 2 * i, 2);
    return fold ? nls_case(c, 0) : c;
}
static u32 ordinal_compare(const u64 *a) {
    if (!a[0] || !a[2] || (int)a[1] < -1 || (int)a[3] < -1 || (u32)a[4] > 1)
        return error(87);
    unsigned left = nls_length(a[0], a[1], 2, 0), right = nls_length(a[2], a[3], 2, 0);
    unsigned n = left < right ? left : right;
    if (n) {
        const u8 *x = access_at(a[0], 2 * n, R), *y = access_at(a[2], 2 * n, R);
        for (unsigned i = 0; i < n; i++) {
            int l = ordinal_unit(x, i, (u32)a[4]), r = ordinal_unit(y, i, (u32)a[4]);
            if (l < 0 || r < 0)
                return error(50);
            if (l != r)
                return l < r ? 1 : 3;
        }
    }
    return left == right ? 2 : left < right ? 1 : 3;
}
static u32 ordinal_failure(u32 code) {
    last_error = code;
    return ~0u;
}
static u32 ordinal_find(const u64 *a) {
    enum { Prefix = 0x100000, Suffix = 0x200000, First = 0x400000, Last = 0x800000 };
    u32 mode = a[0];
    if (mode && mode != Prefix && mode != Suffix && mode != First && mode != Last)
        return ordinal_failure(1004);
    if (!a[1] || !a[3] || (int)a[2] < -1 || (int)a[4] < -1 || (u32)a[5] > 1)
        return ordinal_failure(87);
    unsigned n = nls_length(a[1], a[2], 2, 0), m = nls_length(a[3], a[4], 2, 0);
    last_error = 0;
    if (!m)
        return mode == Last || mode == Suffix ? n : 0;
    if (n < m)
        return ~0u;
    const u8 *s = access_at(a[1], 2 * n, R), *pattern = access_at(a[3], 2 * m, R);
    // Linear prefix search over counted UTF-16. Snapshot the pattern once,
    // including case mapping, so shared guest views cannot change its links.
    SearchUnit *needle = nls_work.pattern;
    int fold = (u32)a[5];
    for (unsigned i = 0, k = 0; i < m; i++) {
        int c = ordinal_unit(pattern, i, fold);
        if (c < 0)
            return ordinal_failure(50);
        needle[i].ch = c;
        while (k && c != needle[k].ch)
            k = needle[k - 1].length;
        k += i && c == needle[k].ch;
        needle[i].length = k;
    }
    u32 result = ~0u;
    unsigned end = mode == Prefix ? m : n;
    for (unsigned i = mode == Suffix ? n - m : 0, k = 0; i < end; i++) {
        int c = ordinal_unit(s, i, fold);
        if (c < 0)
            return ordinal_failure(50);
        while (k && c != needle[k].ch)
            k = needle[k - 1].length;
        k += c == needle[k].ch;
        if (k == m) {
            result = i + 1 - m;
            if (mode != Last)
                break;
            k = needle[k - 1].length;
        }
    }
    return result;
}
