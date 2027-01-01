#pragma once
// Fixed-size inline operations on byte pointers permit unaligned accesses.
// Clang must not lower them to calls back into these freestanding routines.
// Keep a single copy loop in the host ELF, including size-optimized builds.
__attribute__((noinline)) void *memset(void *p, int c, u64 n) {
    u8 *d = p;
    while (n >= 32) {
        __builtin_memset_inline(d, c, 32);
        d += 32;
        n -= 32;
    }
    while (n) {
        *d++ = (u8)c;
        n--;
    }
    return p;
}
__attribute__((noinline)) void *memcpy(void *p, const void *q, u64 n) {
    u8 *d = p;
    const u8 *s = q;
    while (n >= 32) {
        __builtin_memcpy_inline(d, s, 32);
        d += 32;
        s += 32;
        n -= 32;
    }
    while (n) {
        *d++ = *s++;
        n--;
    }
    return p;
}
__attribute__((noinline)) void *memmove(void *dst, const void *src, u64 size) {
    u8 *d = dst;
    const u8 *s = src;
    if (d == s || !size)
        return dst;
    // Copy a full block into an independent temporary before writing any
    // part of it. Source and destination may overlap by a single byte.
    u8 block[32];
    if ((u64)d < (u64)s) {
        while (size >= sizeof block) {
            __builtin_memcpy_inline(block, s, sizeof block);
            __builtin_memcpy_inline(d, block, sizeof block);
            s += sizeof block;
            d += sizeof block;
            size -= sizeof block;
        }
        while (size) {
            *d++ = *s++;
            size--;
        }
    } else {
        while (size >= sizeof block) {
            size -= sizeof block;
            __builtin_memcpy_inline(block, s + size, sizeof block);
            __builtin_memcpy_inline(d + size, block, sizeof block);
        }
        while (size) {
            size--;
            d[size] = s[size];
        }
    }
    return dst;
}
