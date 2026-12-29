// A private guest-only address window above the PE, stacks and call gates.
// Part of the existing NX page pool is used only when pages are committed.
// The sorted index covers at most VirtualPages, independent of reservation size.
#define SPARSE_BASE 0x720000000000ul
#define SPARSE_SPAN (4ul << 40)
enum { SparseLimit = 64 };
typedef struct {
    u64 first, end;
    u32 initial;
} SparseRange;
typedef struct {
    u64 address;
    u16 protect;
} SparsePage;
static SparseRange sparse_ranges[SparseLimit];
static SparsePage sparse_pages[VirtualPages];
static unsigned sparse_count;
static int sparse_address(u64 a) {
    return a - SPARSE_BASE < SPARSE_SPAN;
}
static unsigned dense_limit(void) {
    return private_pages - sparse_count;
}
static SparseRange *sparse_range(u64 address) {
    for (unsigned i = 0; i < SparseLimit; i++) {
        SparseRange *r = sparse_ranges + i;
        if (address >= r->first && address < r->end)
            return r;
    }
    return 0;
}
static unsigned sparse_index(u64 page) {
    unsigned low = 0, high = sparse_count;
    while (low < high) {
        unsigned mid = low + (high - low) / 2;
        if (sparse_pages[mid].address < page)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}
// Every page must exist and pass the permission check before a host
// pointer is returned. Report the first fault for a split CPU operand.
static u8 *sparse_backing(u64 addr, u64 n, int mode, u64 *fault, u16 **protection) {
    if (!n || !sparse_address(addr) || n > SPARSE_BASE + SPARSE_SPAN - addr)
        return 0;
    u64 first = addr & ~(u64)(Page - 1);
    unsigned start = sparse_index(first);
    for (unsigned i = start; first < addr + n; i++, first += Page) {
        if (i == sparse_count || sparse_pages[i].address != first ||
            (virtual_mode(sparse_pages[i].protect) & mode) != (unsigned)mode) {
            if (fault)
                *fault = first > addr ? first : addr;
            if (protection && i < sparse_count && sparse_pages[i].address == first)
                *protection = &sparse_pages[i].protect;
            return 0;
        }
    }
    return private_bytes + (dense_limit() + start) * Page + (addr & (Page - 1));
}
