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
    if ((flags & Commit) && !change_runs(first, end, protect, 1))
        return error(8);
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
    u64 first = addr & ~(u64)(Page - 1);
    u64 end = bytes ? (addr + bytes + Page - 1) & ~(u64)(Page - 1) : r->end;
    if (!change_runs(first, end, 0, 0))
        return error(8);
    unsigned low = sparse_index(first), high = sparse_index(end);
    if (low != high) {
        for (unsigned i = low; i < high; i++) {
            unsigned slot = sparse_pages[i].slot;
            memset(private_bytes + slot * Page, 0, Page);
            resident_tag[slot] = 0;
        }
        while (sparse_floor < private_pages && !resident_tag[sparse_floor])
            ++sparse_floor;
        memmove(sparse_pages + low, sparse_pages + high,
                (sparse_count - high) * sizeof(SparsePage));
        sparse_count -= high - low;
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
    if (!sparse_permissions(first, end - first, 0, 0, 0)) {
        save(old, 4, 1);
        return error(487);
    }
    u32 previous = commit_runs[first_run(first)].protect;
    u8 *out = access_at(old, 4, W);
    if (!change_runs(first, end, protect, 0))
        return error(8);
    encode(out, 4, previous);
    return 1;
}
