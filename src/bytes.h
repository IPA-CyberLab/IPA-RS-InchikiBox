#pragma once
void *memset(void *p, int c, u64 n) {
    for (u64 i = 0; i < n; i++)
        ((u8 *)p)[i] = c;
    return p;
}
void *memcpy(void *p, const void *q, u64 n) {
    for (u64 i = 0; i < n; i++)
        ((u8 *)p)[i] = ((const u8 *)q)[i];
    return p;
}
void *memmove(void *dst, const void *src, u64 size) {
    u8 *d = dst;
    const u8 *s = src;
    if ((u64)d <= (u64)s) {
        for (u64 i = 0; i < size; i++)
            d[i] = s[i];
    } else {
        while (size) {
            size--;
            d[size] = s[size];
        }
    }
    return dst;
}
