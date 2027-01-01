#pragma once
// Both Linux targets are little endian. For a known width copy only
// those bytes, even at an unaligned address or the last byte of a page.
// Under -Os the explicit byte loops otherwise remain on hot paths.
static inline u64 decode(const u8 *p, unsigned n) {
    if (__builtin_constant_p(n) && (n == 2 || n == 4 || n == 8)) {
        u64 value = 0;
        if (n == 8)
            __builtin_memcpy_inline(&value, p, 8);
        else if (n == 4)
            __builtin_memcpy_inline(&value, p, 4);
        else
            __builtin_memcpy_inline(&value, p, 2);
        return value;
    }
    u64 x = 0;
    for (unsigned i = 0; i < n; i++)
        x |= (u64)p[i] << (8 * i);
    return x;
}
static inline void encode(u8 *p, unsigned n, u64 x) {
    if (__builtin_constant_p(n) && (n == 2 || n == 4 || n == 8)) {
        if (n == 8)
            __builtin_memcpy_inline(p, &x, 8);
        else if (n == 4)
            __builtin_memcpy_inline(p, &x, 4);
        else
            __builtin_memcpy_inline(p, &x, 2);
        return;
    }
    for (unsigned i = 0; i < n; i++)
        p[i] = x >> (8 * i);
}
