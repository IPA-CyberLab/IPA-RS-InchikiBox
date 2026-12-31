// A large zero-filled part of one writable section may be omitted from
// the dense layout. Guest RVAs never change. The host mapping is fixed
// before seccomp, and stays within the original per-image allocation.
#include "zeroregion.h"
enum { ImageSpanLimit = 64 * 1024 * 1024 };
#include "codewindow.h"
// Inline only the permissions of one 64 KiB system DLL. Each worker
// has exactly one executable and at most LibraryLimit custom DLLs.
// Their dense page indices remain stable across unload and reloading.
// Never derive a storage index from an untrusted guest address here.
enum { InlineModes = SystemSpan / Page };
static u8 extra_exe_modes[LargeExeLimit / Page - InlineModes];
static u8 extra_dll_modes[LibraryLimit][ImageLimit / Page - InlineModes];
static u8 *extra_mode(const Module *m, u64 page) {
    if (page < InlineModes)
        return 0;
    if (m == &exe)
        return page < LargeExeLimit / Page ? &extra_exe_modes[page - InlineModes] : 0;
    if (page < ImageLimit / Page)
        for (unsigned i = 0; i < LibraryLimit; ++i)
            if (m == libraries + i)
                return &extra_dll_modes[i][page - InlineModes];
    return 0;
}
static void set_image_mode(Module *m, unsigned page, unsigned mode) {
    if (page < InlineModes) {
        m->modes[page] = mode;
        return;
    }
    u8 *p = extra_mode(m, page);
    if (!p)
        fail("image protection index", page);
    *p = mode;
}
static unsigned dense_mode(const Module *m, u64 page) {
    if (page < InlineModes)
        return m->modes[page];
    const u8 *p = extra_mode(m, page);
    return p ? *p : 0;
}
_Static_assert((unsigned)Page == ZeroPage, "zero region guest page size");
typedef struct ZeroSection {
    unsigned first, end;                   // omitted virtual interval, aligned to ZeroBlock
    unsigned used, baseline, limit;        // physical byte offsets within the image
    u16 pages[ImageSpanLimit / ZeroBlock]; // first physical page, zero if absent
} ZeroSection;
_Static_assert(LargeExeLimit / Page < 65536, "physical page numbers fit");
static unsigned image_slot(const Module *m) {
    return m->room ? m->room : Capacity;
}
static unsigned image_storage(const Module *m) {
    return m->retained ? m->retained : image_slot(m);
}
static unsigned module_room(const Module *m) {
    if (m->zero)
        return (m->extent + Capacity - 1) / Capacity * Capacity;
    return image_slot(m);
}
static unsigned dense_length(const Module *m) {
    return m->extent - window_size(m) - (m->zero ? m->zero->end - m->zero->first : 0);
}
static unsigned image_mode(const Module *m, u64 page) {
    const ZeroSection *z = m->zero;
    if (z) {
        if (page >= m->extent / Page)
            return 0;
        if (page >= z->end / Page)
            page -= (z->end - z->first) / Page;
        else if (page >= z->first / Page)
            return R | W;
    }
    if (window_size(m) && page >= main_window.rva / Page) {
        if (page < (main_window.rva + WindowSize) / Page)
            return R | X;
        page -= WindowSize / Page;
    }
    return dense_mode(m, page);
}
// After validating the PE, normally transfer at most half the unused
// image backing. The extended startup profile may use more if it leaves
// at least two MiB free. This is a one-way partition before the first guest
// instruction. Demand-filled code and zero blocks grow only to the new
// lower ceiling. Unexposed file tails are cleared before use as data.
static void partition_image_tail(int extended) {
    ZeroSection *z = exe.zero;
    if (!z || !exe.bytes || private_pages >= VirtualPages || z->limit != image_storage(&exe) ||
        z->limit % Page || z->used > z->limit || z->used < dense_length(&exe) ||
        sparse_count || run_count || spare_pages)
        return;
    unsigned bytes = (z->limit - z->used) / (2 * ZeroBlock) * ZeroBlock;
    if (bytes > VirtualBytes)
        bytes = VirtualBytes;
    if (extended && z->limit - z->used > 2 * VirtualBytes) {
        unsigned available = (z->limit - z->used - VirtualBytes) / ZeroBlock * ZeroBlock;
        bytes = available > BackingPages * Page ? BackingPages * Page : available;
    }
    if (bytes / Page <= private_pages)
        return;
    for (unsigned i = 0; i < private_pages; ++i)
        if (virtual_pages[i].owner)
            return;
    z->limit -= bytes;
    private_bytes = exe.bytes + z->limit;
    private_pages = bytes > VirtualBytes ? VirtualPages : bytes / Page;
    spare_pages = bytes / Page - private_pages;
    // Allocation and commit must still zero every page before exposure,
    // including pages that previously contained raw sections or padding.
}
// The loader and unwinder always see the original section policy.
// The guest can temporarily remove W from data in a private image.
// The map is indexed by virtual page, including unbacked zero ranges.
static u8 locked_pages[LibraryLimit + 1][ImageSpanLimit / Page / 8];
static unsigned mapped_mode(const Module *m, u64 page) {
    unsigned mode = image_mode(m, page);
    if ((mode & W) && m->read_only && page < ImageSpanLimit / Page &&
        (m->read_only[page / 8] & (1u << (page % 8))))
        return mode & ~W;
    return mode;
}
// A pointer into a loader table must stay inside the dense storage.
// Reject references into, or spanning, demand-allocated pages.
static u8 *image_table(const Module *m, u64 offset, u64 n) {
    const ZeroSection *z = m->zero;
    u64 limit = z ? m->extent : image_storage(m);
    if (offset > limit || n > limit - offset)
        fail("image table bounds", offset);
    if (z) {
        if (offset >= z->end)
            offset -= z->end - z->first;
        else if (offset + n > z->first)
            fail("image table in uninitialized range", offset);
    }
    if (window_size(m)) {
        if (offset >= main_window.rva + WindowSize)
            offset -= WindowSize;
        else if (offset + n > main_window.rva)
            fail("image table in paged code", offset);
    }
    return m->bytes + offset;
}
#include "windowpages.h"
// A worker can expose only contiguous pointers to its own Win32 code.
// Keep pointers stable across callbacks. If a range cannot be backed
// contiguously, reject it before returning a partial or aliased span.
static u8 *zero_span(Module *m, unsigned offset, unsigned n, int probe) {
    ZeroSection *z = m->zero;
    if (offset < z->first || offset + n > z->end) {
        if (probe)
            return 0;
        fail("sparse image boundary", m->va + offset);
    }
    unsigned first = offset / ZeroBlock, last = (offset + n - 1) / ZeroBlock;
    unsigned base = 0, next = z->used;
    for (unsigned i = first; i <= last; i++) {
        unsigned pos = z->pages[i] * Page;
        if (!pos) {
            if (probe)
                return 0;
            if (next > z->limit || ZeroBlock > z->limit - next)
                fail("sparse image storage quota", m->va + offset);
            pos = next;
            next += ZeroBlock;
        }
        if (i == first)
            base = pos;
        else if (pos != base + (i - first) * ZeroBlock) {
            if (probe)
                return 0;
            fail("noncontiguous sparse image access", m->va + offset);
        }
    }
    if (next != z->used) {
        for (unsigned i = z->used; i < next; i++)
            m->bytes[i] = 0;
        for (unsigned i = first; i <= last; i++)
            z->pages[i] = (base + (i - first) * ZeroBlock) / Page;
        z->used = next;
    }
    return m->bytes + base + offset % ZeroBlock;
}
