#pragma once
static inline u64 decode(const u8 *p, unsigned n) {
    u64 x = 0;
    for (unsigned i = 0; i < n; i++)
        x |= (u64)p[i] << (8 * i);
    return x;
}
static inline void encode(u8 *p, unsigned n, u64 x) {
    for (unsigned i = 0; i < n; i++)
        p[i] = x >> (8 * i);
}
