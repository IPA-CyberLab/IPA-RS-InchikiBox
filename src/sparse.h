#include "bytes.h"
// A guest-only address window above PE images, stacks and call gates.
// Reserve, commit and resident data each have a separate hard bound.
// No guest pointer here is a host address, mapping or file offset.
#define SPARSE_BASE 0x720000000000ul
#define SPARSE_SPAN (4ul << 40)
enum { SparseLimit = 64, RunLimit = 256, CommitLimit = 128 << 20 };
typedef struct {
    u64 first, end;
    u32 initial;
} SparseRange;
typedef struct {
    u64 first, end;
    u32 protect;
} CommitRun;
typedef struct {
    u64 address;
    unsigned slot;
} SparsePage;
static SparseRange sparse_ranges[SparseLimit];
static CommitRun commit_runs[RunLimit];
static unsigned run_count;
// The dense guest interval never grows. The launcher can dedicate
// up to three more MiB solely to committed sparse pages before the first
// instruction. No code can extend it after publication.
enum { BackingPages = 5 * VirtualPages / 2 };
static unsigned spare_pages;
static unsigned backing_limit(void) {
    return private_pages + spare_pages;
}
static SparsePage sparse_pages[BackingPages];
static u64 resident_tag[BackingPages];
static unsigned sparse_count, sparse_floor;
static int sparse_address(u64 a) {
    return a - SPARSE_BASE < SPARSE_SPAN;
}
static unsigned dense_limit(void) {
    return sparse_count && sparse_floor < private_pages ? sparse_floor : private_pages;
}
static SparseRange *sparse_range(u64 address) {
    for (unsigned i = 0; i < SparseLimit; i++) {
        SparseRange *r = sparse_ranges + i;
        if (address >= r->first && address < r->end)
            return r;
    }
    return 0;
}
static unsigned first_run(u64 addr) {
    unsigned lo = 0, hi = run_count;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        if (commit_runs[mid].end <= addr)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
static int append_run(CommitRun *out, unsigned *count, u64 first, u64 end, u32 protect) {
    if (first >= end || !protect)
        return 1;
    if (*count && out[*count - 1].end == first && out[*count - 1].protect == protect)
        out[*count - 1].end = end;
    else if (*count == RunLimit)
        return 0;
    else
        out[(*count)++] = (CommitRun){first, end, protect};
    return 1;
}
// Build a replacement before publication. A failed split or commit must
// not partially change permissions or consume any committed page budget.
static int change_runs(u64 first, u64 end, u32 protection, int preserve) {
    CommitRun out[RunLimit];
    unsigned n = 0;
    u64 cursor = first;
    for (unsigned i = 0; i < run_count; i++) {
        CommitRun r = commit_runs[i];
        if (r.end <= first) {
            if (!append_run(out, &n, r.first, r.end, r.protect))
                return 0;
            continue;
        }
        if (r.first >= end) {
            if (!append_run(out, &n, cursor, end, protection) ||
                !append_run(out, &n, r.first, r.end, r.protect))
                return 0;
            cursor = end;
            continue;
        }
        u64 begin = r.first < first ? first : r.first;
        u64 stop = r.end < end ? r.end : end;
        if (!append_run(out, &n, r.first, begin, r.protect) ||
            !append_run(out, &n, cursor, begin, protection) ||
            !append_run(out, &n, begin, stop, preserve ? r.protect : protection) ||
            !append_run(out, &n, stop, r.end, r.protect))
            return 0;
        cursor = stop;
    }
    if (!append_run(out, &n, cursor, end, protection))
        return 0;
    u64 bytes = 0;
    for (unsigned i = 0; i < n; i++)
        bytes += out[i].end - out[i].first;
    if (bytes > CommitLimit)
        return 0;
    memcpy(commit_runs, out, n * sizeof(CommitRun));
    run_count = n;
    return 1;
}
static int sparse_permissions(u64 address, u64 n, int mode, u64 *fault, u32 *protect) {
    if (!n || !sparse_address(address) || n > SPARSE_BASE + SPARSE_SPAN - address)
        return 0;
    u64 end = address + n;
    for (unsigned i = first_run(address); address < end; i++) {
        u32 p = i < run_count && commit_runs[i].first <= address ? commit_runs[i].protect : 0;
        if (!p || (virtual_mode(p) & mode) != (unsigned)mode) {
            if (fault)
                *fault = address;
            if (protect)
                *protect = p;
            return 0;
        }
        address = commit_runs[i].end;
    }
    return 1;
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
static int backing_fits(unsigned slot, unsigned count, u64 first) {
    if (slot >= backing_limit() || count > backing_limit() - slot)
        return 0;
    for (unsigned i = 0; i < count; i++) {
        u64 tag = resident_tag[slot + i];
        if ((slot + i < private_pages && virtual_pages[slot + i].owner) ||
            (tag && tag != first + i * Page))
            return 0;
    }
    return 1;
}
// Keep host pointers returned for earlier operands valid when touching a
// second range. Only the small lookup index can move, never live data.
static unsigned find_backing(u64 first, unsigned count, unsigned low, unsigned high) {
    if (count > backing_limit() || count - (high - low) > backing_limit() - sparse_count)
        return BackingPages;
    if (low < high) {
        unsigned slot = sparse_pages[low].slot - (sparse_pages[low].address - first) / Page;
        for (unsigned i = low; i < high; i++)
            if (sparse_pages[i].slot != slot + (sparse_pages[i].address - first) / Page)
                return BackingPages;
        return backing_fits(slot, count, first) ? slot : BackingPages;
    }
    if (low && sparse_pages[low - 1].address + Page == first) {
        unsigned slot = sparse_pages[low - 1].slot + 1;
        if (backing_fits(slot, count, first))
            return slot;
    }
    if (high < sparse_count && first + count * Page == sparse_pages[high].address) {
        unsigned slot = sparse_pages[high].slot - count;
        if (backing_fits(slot, count, first))
            return slot;
    }
    // Prefer the same offset within a 64 KiB block so sequential faults
    // usually occupy a contiguous run, even when first touched in reverse.
    unsigned fallback = BackingPages;
    for (unsigned end = backing_limit(); end >= count; end--) {
        unsigned slot = end - count;
        if (backing_fits(slot, count, first)) {
            if (slot % 16 == first / Page % 16)
                return slot;
            if (fallback == BackingPages)
                fallback = slot;
        }
    }
    return fallback;
}
static u8 *resident_data(u64 addr, u64 n) {
    u64 first = addr & ~(u64)(Page - 1);
    u64 end = (addr + n + Page - 1) & ~(u64)(Page - 1);
    unsigned low = sparse_index(first);
    unsigned count = (end - first) / Page;
    if (count == 1 && low < sparse_count && sparse_pages[low].address == first)
        return private_bytes + sparse_pages[low].slot * Page + (addr - first);
    unsigned high = sparse_index(end);
    unsigned slot = find_backing(first, count, low, high);
    if (slot == BackingPages)
        return 0;
    unsigned growth = count - (high - low);
    if (growth) {
        memmove(sparse_pages + low + count, sparse_pages + high,
                (sparse_count - high) * sizeof(SparsePage));
        for (unsigned i = 0; i < count; i++) {
            u64 tag = first + i * Page;
            if (!resident_tag[slot + i]) {
                memset(private_bytes + (slot + i) * Page, 0, Page);
                resident_tag[slot + i] = tag;
            }
            sparse_pages[low + i] = (SparsePage){tag, slot + i};
        }
        if (!sparse_count || slot < sparse_floor)
            sparse_floor = slot;
        sparse_count += growth;
    }
    return private_bytes + slot * Page + (addr - first);
}
// Classify a failed access without exposing the guest's address or
// silently moving a live page that another operand may reference.
static int resident_fits(u64 addr, u64 n) {
    u64 first = addr & ~(u64)(Page - 1);
    u64 end = (addr + n + Page - 1) & ~(u64)(Page - 1);
    unsigned want = (end - first) / Page - (sparse_index(end) - sparse_index(first));
    unsigned available = backing_limit() - sparse_count;
    for (unsigned i = 0; i < private_pages; i++)
        available -= !!virtual_pages[i].owner;
    return want <= available;
}
// Host-contiguous pointers are an implementation detail. An instruction
// can use two ordinary operands (MOVS) or one 512-byte x64 FP image.
// Only split CPU operands use scratch space, never API or loader buffers.
enum { FxImageBytes = 512 };
typedef struct {
    u8 *first, *second;
    unsigned head, tail, write;
    u8 bytes[FxImageBytes];
} SplitOperand;
static SplitOperand split_operands[2];
static unsigned split_count;
static u8 *split_operand(u64 addr, unsigned n, int mode) {
    unsigned head = Page - addr % Page;
    if (n <= head || (n > 32 && (n != FxImageBytes || (addr & 15))) || (mode & X) ||
        !resident_fits(addr, n))
        return 0;
    if (split_count == 2)
        fail("too many split CPU operands", n);
    u8 *first = resident_data(addr, head);
    u8 *second = resident_data(addr + head, n - head);
    if (!first || !second)
        return 0;
    SplitOperand *s = &split_operands[split_count++];
    s->first = first;
    s->second = second;
    s->head = head;
    s->tail = n - head;
    s->write = mode & W;
    // Copy even for W. A conditional store can leave bytes untouched.
    memcpy(s->bytes, first, head);
    memcpy(s->bytes + head, second, n - head);
    return s->bytes;
}
static void retire_operands(int completed) {
    for (unsigned i = 0; completed && i < split_count; ++i) {
        SplitOperand *s = &split_operands[i];
        if (s->write) {
            memcpy(s->first, s->bytes, s->head);
            memcpy(s->second, s->bytes + s->head, s->tail);
        }
    }
    split_count = 0;
}
static const char *resident_failure(u64 addr, u64 n) {
    if (resident_fits(addr, n))
        return "private resident page contiguity";
    return spare_pages ? "private resident page capacity (extended)"
                       : "private resident page capacity (ordinary)";
}
static u8 *sparse_backing(u64 addr, u64 n, int mode, u64 *fault, u32 *protect) {
    if (!sparse_permissions(addr, n, mode, fault, protect))
        return 0;
    u8 *p = resident_data(addr, n);
    if (!p && protect)
        *protect = ~0u;
    return p;
}
