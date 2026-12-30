// Guest secure CRT and C-locale byte operations. Lengths count code units,
// including the final NUL in the destination capacity, never UTF-8 glyphs.
enum {
    CopyBytes,
    MoveBytes,
    Copy,
    Append,
    LimitedCopy,
    LimitedAppend,
    FoldCompare,
    FoldLimited,
    FoldBytes,
    UntilByte,
    Token,
    SavedToken
};
static u64 bounded_bytes(u64 dst, u64 size, u64 src, u64 n, unsigned width, int move, int legacy) {
    if (!n)
        return 0;
    if (!dst)
        return crt_bad_argument(legacy, 22);
    if (!src || n > size) {
        // memmove_s leaves its destination intact on error. memcpy_s
        // clears exactly the declared destination before calling back.
        if (!move && size) {
            if (size > CrtScanBytes / width)
                fail("CRT memory clear limit", size);
            crt_transfer(Apimemset, dst, 0, size * width);
        }
        return crt_bad_argument(legacy, src ? 34 : 22);
    }
    if (n > CrtScanBytes / width)
        fail("CRT memory copy limit", n);
    crt_transfer(move ? Apimemmove : Apimemcpy, dst, src, n * width);
    return 0;
}
static u64 bounded_text(const u64 *a, unsigned op, unsigned width, int legacy) {
    u64 dst = a[0], size = a[1], src = a[2];
    int append = op == Append || op == LimitedAppend;
    int limited = op == LimitedCopy || op == LimitedAppend;
    int truncate = limited && a[3] == ~0ul;
    u64 count = limited ? a[3] : ~0ul;
    if (!dst && !size && !count)
        return 0;
    if (!dst || !size)
        return crt_bad_argument(legacy, 22);
    if (count && !src) {
        save(dst, width, 0);
        return crt_bad_argument(legacy, 22);
    }
    u64 start = append ? crt_length(dst, width, size) : 0;
    if (start == size) {
        save(dst, width, 0);
        return crt_bad_argument(legacy, 22);
    }
    u64 room = size - start;
    // A bounded source can end right at an inaccessible page. Do not
    // inspect a terminator after an explicit count or beyond the capacity.
    u64 copied = crt_length(src, width, count < room ? count : room);
    u64 keep = copied == room && truncate ? room - 1 : copied;
    if (dst > ~0ul - (start + keep + 1) * width)
        fail("CRT bounded string address", dst);
    u64 target = dst + start * width;
    if (keep)
        crt_transfer(Apimemcpy, target, src, keep * width);
    if (copied == room && !truncate) {
        save(dst, width, 0);
        return crt_bad_argument(legacy, 34);
    }
    save(target + keep * width, width, 0);
    return keep != copied ? 80 : 0;
}
static u32 crt_ascii_lower(u32 c) {
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}
static u64 crt_fold(const u64 *a, unsigned op, unsigned width, int legacy) {
    u64 n = op == FoldCompare ? ~0ul : a[2];
    if (n && (!a[0] || !a[1])) {
        crt_bad_argument(legacy, 22);
        return 0x7fffffffu;
    }
    for (u64 i = 0; i < n; i++) {
        u32 x = crt_ascii_lower(crt_unit(a[0], width, i));
        u32 y = crt_ascii_lower(crt_unit(a[1], width, i));
        if (x != y) {
            // Only the ARM64 UCRT byte-string entry points compared high
            // bytes as signed char. The process locale here is C.
            if (arm && !legacy && width == 1 && op != FoldBytes)
                return (u32)((int)(signed char)x - (int)(signed char)y);
            return x - y;
        }
        if (!x && op != FoldBytes)
            break;
    }
    return 0;
}
static u64 crt_tokenize(const u64 *a, unsigned width, int saved, int legacy) {
    // The plain entry points keep independent cursors per thread,
    // module and character width. Secure entry points use guest storage.
    u64 *slot = &threads[running].tokens[legacy][width - 1];
    u64 context = saved ? a[2] : 0;
    if (!a[1] || (saved && !context)) {
        crt_bad_argument(legacy, 22);
        return 0;
    }
    u64 pos = a[0] ? a[0] : saved ? load(context, 8) : *slot;
    if (!pos) {
        crt_bad_argument(legacy, 22);
        return 0;
    }
    u64 skip = crt_members(pos, a[1], width, CrtSpan);
    u64 begin = pos + skip * width;
    u64 n = crt_members(begin, a[1], width, CrtReject);
    u64 end = begin + n * width;
    if (load(end, width)) {
        save(end, width, 0);
        end += width;
    }
    if (saved)
        save(context, 8, end);
    else
        *slot = end;
    return n ? begin : 0;
}
static u64 crt_bounded_api(unsigned id, const u64 *a) {
    unsigned width, op;
    int legacy = services[id].module == Msvcrt;
    switch (id) {
#define SELECT_Modern(name) case Api##name:
#define SELECT_Legacy(name) case ApiOld##name:
#define SELECT_Both(name) SELECT_Modern(name) SELECT_Legacy(name)
#define CRT_BOUND(kind, name, count, unit, method)                                                 \
    SELECT_##kind(name) width = unit;                                                              \
    op = method;                                                                                   \
    break;
#include "crtbounded.def"
#undef CRT_BOUND
#undef SELECT_Both
#undef SELECT_Modern
#undef SELECT_Legacy
    default:
        fail("unknown bounded CRT service", id);
    }
    switch (op) {
    case CopyBytes:
    case MoveBytes:
        return bounded_bytes(a[0], a[1], a[2], a[3], width, op == MoveBytes, legacy);
    case FoldCompare:
    case FoldLimited:
    case FoldBytes:
        return crt_fold(a, op, width, legacy);
    case UntilByte: {
        u64 p = crt_char(a[1], a[2], 1, a[3], 1, 0);
        u64 n = p ? p - a[1] + 1 : a[3];
        crt_transfer(Apimemcpy, a[0], a[1], n);
        return p ? a[0] + n : 0;
    }
    case Token:
    case SavedToken:
        return crt_tokenize(a, width, op == SavedToken, legacy);
    default:
        return bounded_text(a, op, width, legacy);
    }
}
