#include "bytes.h"
// A separate guest address interval for explicit large thread stacks.
// Fixed TEB addresses and the small default layout stay independent of the
// amount of backing available under the worker's address-space limit.
#define WIDE_STACKS (STACK + 0x20000000ul)
enum {
    StackSlots = 8,
    StackPoolLimit = 8 << 20,
    StackReserveLimit = 64 << 20,
    StackInterval = StackReserveLimit * 2,
    StackReserveFlag = 0x10000
};
typedef struct {
    unsigned reserve, commit, offset, capacity;
} StackRegion;
static StackRegion stack_regions[StackSlots];
static u8 *stack_pool;
static unsigned stack_pool_size;
static u64 default_stack_reserve, default_stack_commit;
// A guaranteed area and its guard are carved out of existing private
// backing. Normal stack growth may never consume this area as a side
// effect of a loader probe, a host API or another guest thread.
typedef struct {
    unsigned bytes;
    int tripped;
} StackGuarantee;
static StackGuarantee guarantees[StackSlots];
static unsigned stack_capacity(unsigned index) {
    return stack_regions[index].reserve ? stack_regions[index].capacity : StackSize;
}
static unsigned stack_emergency(unsigned index) {
    StackGuarantee g = guarantees[index];
    return g.bytes && !g.tripped ? g.bytes + Page : 0;
}
static unsigned stack_bytes(unsigned index) {
    unsigned normal = stack_capacity(index) - stack_emergency(index);
    unsigned commit = stack_regions[index].reserve ? stack_regions[index].commit : StackSize;
    return commit < normal ? commit : normal;
}
static u64 stack_top(unsigned index) {
    return stack_regions[index].reserve ? WIDE_STACKS + index * StackInterval + StackReserveLimit
                                        : SMALL_STACK(index) + StackSize;
}
static u64 stack_floor(unsigned index) {
    return stack_top(index) - stack_bytes(index);
}
static u64 stack_allocation(unsigned index) {
    return stack_top(index) -
           (stack_regions[index].reserve ? stack_regions[index].reserve : StackSize);
}
// A virtual reservation need not fit in the backing pool. Charge enough
// storage for every initially committed page before publishing the TID.
// The first available hole also bounds future expansion of this stack.
static int find_stack_space(unsigned bytes, unsigned *offset) {
    unsigned start = 0;
    while (start + bytes <= stack_pool_size) {
        unsigned end = start;
        for (unsigned i = 1; i < thread_count; ++i) {
            const StackRegion *r = stack_regions + i;
            if ((thread_memory & (1u << i)) && r->capacity > StackSize &&
                r->offset < start + bytes && end < r->offset + r->capacity)
                end = r->offset + r->capacity;
        }
        if (start == end) {
            *offset = start;
            return 1;
        }
        start = end;
    }
    return 0;
}
static int plan_stack(u64 bytes, u32 flags, StackRegion *out) {
    *out = (StackRegion){0};
    int reservation = !!(flags & StackReserveFlag);
    if (reservation && !bytes)
        bytes = default_stack_reserve;
    if (bytes <= StackSize && (!reservation || default_stack_commit <= StackSize))
        return 1;
    u64 reserve = reservation ? bytes : default_stack_reserve;
    u64 commit = reservation ? default_stack_commit : bytes;
    if (commit > StackPoolLimit || reserve > StackReserveLimit)
        return 0;
    if (!commit)
        commit = Page;
    commit = (commit + Page - 1) & ~(u64)(Page - 1);
    if (commit >= reserve)
        reserve = (commit + 0xffffful) & ~0xffffful;
    reserve = (reserve + 65535) & ~65535ul;
    unsigned size = reserve < StackPoolLimit ? reserve : StackPoolLimit;
    while (size > StackSize) {
        unsigned start;
        if (stack_pool && find_stack_space(size, &start)) {
            *out = (StackRegion){reserve, commit, start, size};
            return 1;
        }
        if (size == commit)
            return 0;
        size = (size / 2) & ~(Page - 1u);
        if (size < commit)
            size = commit;
    }
    if (commit > StackSize)
        return 0;
    *out = (StackRegion){reserve, commit, 0, StackSize};
    return 1;
}
static u8 *stack_storage_end(unsigned index, const StackRegion *s) {
    return s->capacity == StackSize ? extra_stack + (index - 1) * STRIDE + StackSize
                                    : stack_pool + s->offset + s->capacity;
}
static void assign_stack(unsigned index, StackRegion region) {
    guarantees[index] = (StackGuarantee){0};
    stack_regions[index] = region;
    if (region.reserve)
        memset(stack_storage_end(index, &region) - region.commit, 0, region.commit);
}
static void refresh_stack_limit(unsigned i) {
    u8 *teb = i ? extra_stack + (i - 1) * STRIDE + StackSize : environment;
    encode(teb + 16, 8, stack_floor(i));
}
static u64 emergency_end(unsigned i) {
    return stack_top(i) - stack_capacity(i) + stack_emergency(i);
}
static int stack_protected(unsigned i, u64 addr) {
    return stack_emergency(i) && addr >= stack_allocation(i) && addr < emergency_end(i);
}
static int consume_stack_guard(unsigned i, u64 addr) {
    u64 edge = emergency_end(i);
    if (running != i || !stack_emergency(i) || stack_floor(i) != edge || addr < edge - Page ||
        addr >= edge)
        return 0;
    StackRegion *s = stack_regions + i;
    if (s->reserve && s->commit < s->capacity) {
        memset(stack_storage_end(i, s) - s->capacity, 0, s->capacity - s->commit);
        s->commit = s->capacity;
    }
    guarantees[i].tripped = 1;
    refresh_stack_limit(i);
    return 1;
}
// A CPU access by its owning thread can commit the adjacent guard page.
// Probes from another thread, guest APIs and optional lookaheads cannot
// change the stack limit. Never grant execute access to a stack.
static u8 *wide_stack_address(u64 addr, u64 n, int mode, int cpu) {
    unsigned i = (addr - WIDE_STACKS) / StackInterval;
    if (!i || i >= thread_count || !(thread_memory & (1u << i)) || (mode & X))
        return 0;
    StackRegion *s = stack_regions + i;
    u64 off = addr - stack_allocation(i);
    if (!s->reserve || off >= s->reserve || n > s->reserve - off)
        return 0;
    unsigned floor = s->reserve - s->commit;
    if (off < floor) {
        if (cpu != 1 || i != running || floor - off > Page || s->commit >= s->capacity)
            return 0;
        memset(stack_storage_end(i, s) - s->commit - Page, 0, Page);
        s->commit += Page;
        // TEB.NtTib.StackLimit, within this thread's fixed private slot.
        refresh_stack_limit(i);
    }
    return stack_storage_end(i, s) - (s->reserve - off);
}
