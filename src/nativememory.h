#include "nterrors.h"
// The only process token implemented here is NtCurrentProcess. The guest
// page size and guest allocation granularity do not depend on the host.
enum {
    NtNoMemory = 0xc0000017u,
    NtConflict = 0xc0000018u,
    NtFreeFailed = 0xc000001au,
    NtBadProtection = 0xc0000045u,
    NtNotBase = 0xc000009fu,
    NtNoAllocation = 0xc00000a0u,
};
static u32 native_memory(unsigned id, const u64 *a) {
    if (a[0] != ~0ul)
        return NtBadHandle;
    if (id == ApiNtQueryVirtualMemory) {
        if ((u32)a[2] != 0)
            return NtUnsupported;
        if (a[4] < 48)
            return NtShort;
        if (!a[3])
            return NtFault;
        if (a[5])
            access_at(a[5], 8, W);
        u64 size = query_pages(a[1], a[3], a[4]);
        if (!size)
            return NtBadParameter;
        if (a[5])
            save(a[5], 8, size);
        return 0;
    }
    int allocate = id == ApiNtAllocateVirtualMemory;
    if (!allocate && id != ApiNtFreeVirtualMemory)
        fail("unknown NT virtual memory API", id);
    u64 location = a[1], length = a[allocate ? 3 : 2];
    if (!location || !length)
        return NtFault;
    // Probe both in/out parameters before changing the page table.
    u64 addr = load(location, 8), bytes = load(length, 8);
    access_at(location, 8, W);
    access_at(length, 8, W);
    u64 first, size;
    if (allocate) {
        u32 how = a[4], protection = a[5];
        if (a[2] || (how & ~(Reserve | Commit)))
            return NtUnsupported;
        if (!how)
            return NtBadParameter;
        if (!allowed_protection(protection))
            return NtBadProtection;
        if (!bytes)
            return NtBadParameter;
        first = allocate_pages(addr, bytes, how, protection);
        if (!first)
            return last_error == 8 ? NtNoMemory : NtConflict;
        size = (bytes + (addr ? addr - first : 0) + Page - 1) & ~(u64)(Page - 1);
    } else {
        u32 how = a[3];
        if ((how != Release && how != Decommit) || (how == Release && bytes))
            return NtBadParameter;
        if (sparse_address(addr)) {
            SparseRange *r = sparse_range(addr);
            if (!r)
                return NtNoAllocation;
            if (!bytes && addr != r->first)
                return NtNotBase;
            first = addr & ~(u64)(Page - 1);
            if (bytes > r->end - addr)
                return NtFreeFailed;
            size = bytes ? (bytes + addr - first + Page - 1) & ~(u64)(Page - 1) : r->end - first;
            if (!free_sparse(addr, bytes, how))
                return NtFreeFailed;
            save(location, 8, first);
            save(length, 8, size);
            return 0;
        }
        u64 offset = addr - VIRTUAL_BASE;
        if (offset >= VirtualBytes || !virtual_pages[offset / Page].owner)
            return NtNoAllocation;
        unsigned page = offset / Page;
        first = VIRTUAL_BASE + page * Page;
        if (!bytes && (addr != first || virtual_pages[page].owner != page + 1))
            return NtNotBase;
        unsigned end = region_end(page, 0);
        if (!free_pages(addr, bytes, how))
            return NtFreeFailed;
        size = bytes ? (bytes + addr - first + Page - 1) & ~(u64)(Page - 1) : (end - page) * Page;
    }
    save(location, 8, first);
    save(length, 8, size);
    return 0;
}
