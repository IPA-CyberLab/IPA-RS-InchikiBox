#ifndef IB_ZERO_REGION_H
#define IB_ZERO_REGION_H
// Only a wholly uninitialized, writable, non-executable run can be
// omitted. Keep a page on either side and round inwards to whole blocks.
// Both the loader and the read-only diagnostic use guest page sizes.
enum { ZeroBlock = 65536, ZeroPage = 4096 };
static inline unsigned zero_region(u64 va, u64 memory, u64 raw, u64 flags, u64 *start) {
    if (memory <= raw + 2 * ZeroPage || (flags & 0xe0000000u) != 0xc0000000u)
        return 0;
    u64 first = (va + raw + ZeroPage + ZeroBlock - 1) / ZeroBlock * ZeroBlock;
    u64 end = (va + memory - ZeroPage) / ZeroBlock * ZeroBlock;
    *start = first;
    return end > first ? end - first : 0;
}
#endif
