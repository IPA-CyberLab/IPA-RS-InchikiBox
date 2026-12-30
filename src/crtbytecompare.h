enum { CrtScanBytes = 16 * 1024 * 1024 };
// Only ARM64 strncmp uses this magnitude. The caller has already found
// the first unequal unsigned bytes, so no later byte can affect ordering.
static u32 crt_byte_window(u64 p, unsigned first, unsigned shift) {
    unsigned high = (first << shift) & 255;
    // Never cross a guest page or acquire a shared view for lookahead.
    // OptionalRead is non-faulting and cannot consume PAGE_GUARD.
    if (shift && p % Page != Page - 1) {
        const u8 *next = resolve_address(p + 1, 1, R, OptionalRead);
        if (next)
            high |= *next >> (8 - shift);
    }
    return high;
}
static int crt_arm_difference(u64 left, u64 right, u64 limit, u64 i, unsigned a, unsigned b) {
    // With differing alignments, short strings and the leading bytes of
    // a long comparison are scalar. Otherwise the first different bit
    // determines the high bit in each compared byte of an 8-byte group.
    if (!a || (((left ^ right) & 7) && (limit < 16 || i < ((0ul - left) & 7))))
        return (int)a - (int)b;
    unsigned shift = __builtin_clz((a ^ b) << 24);
    if (((left + i) & 7) == 7 || i == CrtScanBytes - 1)
        return (int)((a << shift) & 255) - (int)((b << shift) & 255);
    int x = crt_byte_window(left + i, a, shift);
    int y = crt_byte_window(right + i, b, shift);
    return x - y;
}
