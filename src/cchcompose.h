// All guest input is read before any caller-owned output is updated. These
// helpers do not enter a guest callback, the scheduler or another text scan.
enum {
    CchAllowLong = 1,
    CchForceLong = 2,
    CchForceShort = 4,
    CchKeep = 8,
    CchExtended = 16,
    CchTrailing = 32,
    CchNoMemory = 0x8007000eu
};
static int cch_options(u32 flags) {
    unsigned force = flags & (CchForceLong | CchForceShort);
    return !(flags & ~63u) && (!force || (flags & CchAllowLong)) &&
           force != (CchForceLong | CchForceShort);
}
static u32 cch_join(CchText left, CchText right, int append, CchText *path) {
    unsigned count = left.n, start = 0;
    int unc = cch_prefix(right, u"\\\\");
    if (!count || unc || cch_drive_at(right, 0))
        count = 0;
    else if (append && cch_at(right, 0) == '\\')
        start = 1;
    else if (cch_at(right, 0) == '\\') {
        CchRoot root = cch_root(left);
        count = root.root;
        if (count && cch_at(left, count - 1) == '\\')
            --count;
    }
    unsigned slash =
        count && right.n > start && cch_at(right, start) != '\\' && cch_at(left, count - 1) != '\\';
    unsigned length = count + slash + right.n - start;
    if (length >= CchMax)
        return CchTooLong;
    u16 *joined = text_work->paths.joined;
    if (count)
        memcpy(joined, left.data, 2 * count);
    if (slash)
        joined[count++] = '\\';
    if (right.n > start)
        memcpy(joined + count, right.data + 2 * start, 2 * (right.n - start));
    joined[length] = 0;
    *path = (CchText){(const u8 *)joined, length};
    return 0;
}
// Keep drive and UNC roots outside the portion that ".." can remove.
static u32 cch_reduce(CchText input, u32 flags, unsigned *length) {
    CchRoot root = cch_root(input);
    u16 *out = text_work->paths.result;
    unsigned floor = root.skip, used = floor;
    if (floor)
        memcpy(out, input.data, 2 * floor);
    for (unsigned i = floor; i < input.n;) {
        if (cch_at(input, i) == '\\') {
            ++i;
            continue;
        }
        unsigned first = i;
        while (i < input.n && cch_at(input, i) != '\\')
            ++i;
        unsigned n = i - first;
        if (cch_at(input, first) == '.') {
            if (n == 1)
                continue;
            if (n == 2 && cch_at(input, first + 1) == '.') {
                while (used > floor && out[used - 1] != '\\')
                    --used;
                if (used > floor)
                    --used;
                continue;
            }
        }
        if (n > 256 && !(flags & (CchAllowLong | CchExtended)))
            return CchTooLong;
        if (used > floor)
            out[used++] = '\\';
        if (used + n >= CchMax)
            return CchTooLong;
        memcpy(out + used, input.data + 2 * first, 2 * n);
        used += n;
    }
    if (!(flags & (CchKeep | CchExtended))) {
        while (used > floor && (out[used - 1] == '.' || out[used - 1] == ' ')) {
            if (used > floor + 1 && out[used - 1] == '.' && out[used - 2] == '*')
                break;
            --used;
        }
    }
    int trailing = (flags & CchTrailing) || (input.n && cch_at(input, input.n - 1) == '\\');
    if (!used || (used == 2 && cch_drive_at(input, 0)) || (trailing && out[used - 1] != '\\')) {
        if (used + 1 >= CchMax)
            return CchTooLong;
        out[used++] = '\\';
    }
    int extended = flags & CchExtended;
    if (used >= ShellPathLimit && !extended) {
        if (!(flags & CchAllowLong))
            return CchTooLong;
        extended = !(flags & CchForceLong);
    }
    if (extended && !cch_prefix(input, u"\\\\?\\")) {
        unsigned skip = root.server ? 2 : 0;
        if (!skip && !(cch_drive_at(input, 0) && cch_at(input, 2) == '\\'))
            return CchInvalid;
        unsigned prefix = skip ? 8 : 4;
        if (used + prefix - skip >= CchMax)
            return CchTooLong;
        memmove(out + prefix, out + skip, 2 * (used - skip));
        memcpy(out, u"\\\\?\\UNC\\", 2 * prefix);
        used += prefix - skip;
    }
    out[used] = 0;
    *length = used;
    return 0;
}
static u32 cch_build(unsigned id, const u64 *a, int alloc, u64 dest) {
    int append = id == ApiPathCchAppend || id == ApiPathCchAppendEx;
    int combine = id == ApiPathCchCombine || id == ApiPathCchCombineEx || id == ApiPathAllocCombine;
    u64 limit = alloc ? CchMax : a[1];
    u64 first = a[alloc || append ? 0 : 2];
    u64 second = combine ? a[alloc ? 1 : 3] : append ? a[2] : 0;
    u32 flags = 0;
    if (alloc)
        flags = a[combine ? 2 : 1];
    else if (id == ApiPathCchCanonicalizeEx || id == ApiPathCchAppendEx)
        flags = a[3];
    else if (id == ApiPathCchCombineEx)
        flags = a[4];
    if (!limit || limit > CchMax || !cch_options(flags) || (alloc && !first && !second) ||
        (append && !second) || (id == ApiPathCchCanonicalize && !first))
        return CchInvalid;
    if (limit <= ShellPathLimit)
        flags &= ~(CchAllowLong | CchForceLong | CchForceShort);
    CchText left = {0}, right = {0}, joined;
    if (first && !cch_read(first, append ? limit : CchMax, &left))
        return append ? CchInvalid : CchTooLong;
    if (second && !cch_read(second, CchMax, &right))
        return CchTooLong;
    u32 status = cch_join(left, right, append, &joined);
    if (status)
        return status;
    // Apply MAX_PATH to the canonical DOS or UNC spelling. Work only
    // in the private copy. The extended output option retains its prefix.
    if (!(flags & CchExtended) && cch_prefix(joined, u"\\\\?\\")) {
        unsigned skip = 0;
        if (cch_drive_at(joined, 4))
            skip = 4;
        else if (cch_prefix(joined, u"\\\\?\\UNC\\")) {
            skip = 6;
            text_work->paths.joined[skip] = '\\';
        }
        joined.data += 2 * skip;
        joined.n -= skip;
    }
    unsigned n;
    status = cch_reduce(joined, flags, &n);
    if (status)
        return status;
    if (n >= limit)
        return CchShort;
    unsigned bytes = (n + 1) * 2;
    u64 target = dest;
    if (alloc) {
        Block *b = allocate(bytes, LocalFixed);
        if (!b)
            return CchNoMemory;
        target = b->handle;
    }
    memcpy(access_at(target, bytes, W), text_work->paths.result, bytes);
    if (alloc)
        save(dest, 8, target);
    return 0;
}
static u32 cch_compose(unsigned id, const u64 *a) {
    int alloc = id == ApiPathAllocCanonicalize || id == ApiPathAllocCombine;
    u64 dest = alloc ? a[id == ApiPathAllocCombine ? 3 : 2] : a[0];
    if (!dest)
        return CchInvalid;
    if (alloc)
        access_at(dest, 8, W);
    u32 status = cch_build(id, a, alloc, dest);
    if (alloc && status)
        save(dest, 8, 0);
    return status;
}
