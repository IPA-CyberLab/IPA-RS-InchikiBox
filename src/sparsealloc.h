// Keep committed guest pages in ascending address order in the tail of
// private_bytes. The interpreter retains guest addresses across API gates,
// never a pointer into this packed store. No mmap, mprotect or extra quota.
static int commit_sparse(u64 first, u64 end, u32 protect) {
    unsigned low = sparse_index(first), high = sparse_index(end);
    u64 pages = (end - first) / Page;
    if (pages > private_pages)
        return error(8);
    unsigned growth = (unsigned)pages - (high - low);
    if (!growth)
        return 1;
    if (growth > dense_limit())
        return error(8);
    for (unsigned i = dense_limit() - growth; i < dense_limit(); ++i)
        if (virtual_pages[i].owner)
            return error(8);
    // Capacity is checked before moving any bytes. Merge islands of
    // committed pages without changing an existing page's protection.
    u8 *src = private_bytes + dense_limit() * Page;
    u8 *dst = src - growth * Page;
    memmove(dst, src, low * Page);
    memmove(sparse_pages + low + growth, sparse_pages + low,
            (sparse_count - low) * sizeof(SparsePage));
    unsigned read = low + growth;
    for (unsigned i = low; first < end; first += Page, i++) {
        if (read < high + growth && sparse_pages[read].address == first) {
            sparse_pages[i] = sparse_pages[read];
            if (read != i)
                memmove(dst + i * Page, dst + read * Page, Page);
            read++;
        } else {
            sparse_pages[i] = (SparsePage){first, protect};
            memset(dst + i * Page, 0, Page);
        }
    }
    sparse_count += growth;
    return 1;
}
static u64 allocate_sparse(u64 addr, u64 bytes, u32 flags, u32 protect) {
    if (bytes > SPARSE_SPAN)
        return error(8);
    u64 first = addr & ~(u64)((flags & Reserve ? Granularity : Page) - 1);
    u64 end;
    SparseRange *slot = 0;
    if (!addr) {
        first = SPARSE_BASE;
        bytes = (bytes + Page - 1) & ~(u64)(Page - 1);
        // Reservations are bounded, including the search for a free gap.
        for (;;) {
            if (first > SPARSE_BASE + SPARSE_SPAN - bytes)
                return error(8);
            end = first + bytes;
            u64 next = first;
            for (unsigned i = 0; i < SparseLimit; i++) {
                const SparseRange *r = sparse_ranges + i;
                if (r->first < end && next < r->end)
                    next = r->end;
            }
            if (next == first)
                break;
            first = (next + Granularity - 1) & ~(u64)(Granularity - 1);
        }
    } else {
        if (bytes > SPARSE_BASE + SPARSE_SPAN - addr)
            return error(487);
        end = (addr + bytes + Page - 1) & ~(u64)(Page - 1);
    }
    if (flags & Reserve) {
        for (unsigned i = 0; i < SparseLimit; i++) {
            SparseRange *r = sparse_ranges + i;
            if (r->first < end && first < r->end)
                return error(487);
            if (!slot && !r->first)
                slot = r;
        }
        if (!slot)
            return error(8);
    } else {
        SparseRange *r = sparse_range(first);
        if (!r || end > r->end)
            return error(487);
    }
    if ((flags & Commit) && !commit_sparse(first, end, protect))
        return 0;
    if (slot)
        *slot = (SparseRange){first, end, protect};
    return first;
}
static int free_sparse(u64 addr, u64 bytes, u32 how) {
    if ((how != Release && how != Decommit) || (how == Release && bytes))
        return error(87);
    SparseRange *r = sparse_range(addr);
    if (!r || (!bytes && addr != r->first) || bytes > r->end - addr)
        return error(487);
    u64 end = bytes ? (addr + bytes + Page - 1) & ~(u64)(Page - 1) : r->end;
    unsigned low = sparse_index(addr & ~(u64)(Page - 1)), high = sparse_index(end);
    if (low != high) {
        unsigned removed = high - low;
        u8 *data = private_bytes + dense_limit() * Page;
        memmove(data + removed * Page, data, low * Page);
        memset(data, 0, removed * Page);
        memmove(sparse_pages + low, sparse_pages + high,
                (sparse_count - high) * sizeof(SparsePage));
        sparse_count -= removed;
    }
    if (how == Release)
        *r = (SparseRange){0};
    return 1;
}
static int protect_sparse(u64 addr, u64 bytes, u32 protect, u64 old) {
    SparseRange *r = sparse_range(addr);
    if (!bytes || !r || bytes > r->end - addr)
        return error(487);
    u64 first = addr & ~(u64)(Page - 1);
    u64 end = (addr + bytes + Page - 1) & ~(u64)(Page - 1);
    unsigned low = sparse_index(first), high = sparse_index(end);
    if (high - low != (end - first) / Page) {
        save(old, 4, 1);
        return error(487);
    }
    save(old, 4, sparse_pages[low].protect);
    for (unsigned i = low; i < high; i++)
        sparse_pages[i].protect = protect;
    return 1;
}
