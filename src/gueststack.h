// The system stack and GetCurrentThreadStackLimits belong to the thread.
// User code may have switched SP to a committed VirtualAlloc region. Use
// only one contiguous read/write run of a single private reservation for
// the active frame. Never widen the thread's stack, bypass PAGE_GUARD or
// accept an image, mapped section, heap, TEB, or another thread's stack.
static int guest_stack_bounds(u64 sp, u64 *low, u64 *high) {
    u64 base = stack_floor(running);
    if (sp - base <= stack_bytes(running)) {
        *low = base;
        *high = stack_top(running);
        return 1;
    }
    if (!sp)
        return 0;
    u64 at = sp - 1;
    if (sparse_address(at)) {
        const SparseRange *r = sparse_range(at);
        unsigned i = first_run(at);
        if (!r || i >= run_count || commit_runs[i].first > at || commit_runs[i].protect != 4)
            return 0;
        const CommitRun *c = commit_runs + i;
        *low = c->first > r->first ? c->first : r->first;
        *high = c->end < r->end ? c->end : r->end;
        return 1;
    }
    u64 off = at - VIRTUAL_BASE;
    unsigned end = dense_limit();
    if (off >= end * Page)
        return 0;
    unsigned first = off / Page, last = first + 1, owner = virtual_pages[first].owner;
    if (!owner || virtual_pages[first].protect != 4)
        return 0;
    while (first && virtual_pages[first - 1].owner == owner && virtual_pages[first - 1].protect == 4)
        --first;
    while (last < end && virtual_pages[last].owner == owner && virtual_pages[last].protect == 4)
        ++last;
    *low = VIRTUAL_BASE + first * Page;
    *high = VIRTUAL_BASE + last * Page;
    return 1;
}
static int guest_stack_room(u64 sp, unsigned bytes) {
    u64 low, high;
    return guest_stack_bounds(sp, &low, &high) && sp - low >= bytes;
}
static int same_active_stack(u64 sp) {
    u64 low, high;
    return guest_stack_bounds(reg[arm ? 31 : 4], &low, &high) && sp >= low && sp <= high;
}
