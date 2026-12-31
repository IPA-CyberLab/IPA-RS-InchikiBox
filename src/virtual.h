// RAM backing is always host RW and NX. Execute permission is interpreted
// only by the guest CPU. Never accept a writable executable mapping.
enum {
    Commit = 0x1000,
    Reserve = 0x2000,
    Decommit = 0x4000,
    Release = 0x8000,
    FreeState = 0x10000,
    PrivateState = 0x20000,
    Granularity = 65536
};
#include "sparsealloc.h"
static int allowed_protection(u32 p) {
    return p == 1 || virtual_mode(p & ~GuardPage) != 0;
}
static unsigned region_end(unsigned first, int same_protect) {
    unsigned i = first + 1;
    while (i < private_pages && virtual_pages[i].owner == virtual_pages[first].owner &&
           (!same_protect || virtual_pages[i].protect == virtual_pages[first].protect))
        i++;
    return i;
}
static int page_span(u64 addr, u64 bytes, unsigned *begin, unsigned *end) {
    u64 off = addr - VIRTUAL_BASE;
    if (!bytes || off >= private_pages * Page || bytes > private_pages * Page - off)
        return 0;
    *begin = off / Page;
    *end = (off + bytes + Page - 1) / Page;
    return 1;
}
static u64 allocate_pages(u64 addr, u64 bytes, u32 flags, u32 protect) {
    if (!flags || (flags & ~(Commit | Reserve)) || !bytes || !allowed_protection(protect))
        return error(87);
    if (sparse_address(addr))
        return allocate_sparse(addr, bytes, flags, protect);
    if (!addr && (bytes > private_pages * Page || (flags == Reserve && bytes > 2 * Granularity)))
        return allocate_sparse(0, bytes, flags | Reserve, protect);
    if (bytes > private_pages * Page)
        return error(8);
    unsigned first, end;
    if (!addr) {
        flags |= Reserve;
        unsigned pages = (bytes + Page - 1) / Page;
        for (first = 0; first + pages <= private_pages; first += Granularity / Page)
            if (!virtual_pages[first].owner && region_end(first, 0) >= first + pages)
                break;
        end = first + pages;
        if (end > dense_limit()) {
            if (flags == Reserve || (bytes > 2 * Granularity && bytes < private_pages * Page))
                return allocate_sparse(0, bytes, flags, protect);
            return error(8);
        }
    } else {
        if (!page_span(addr, bytes, &first, &end))
            return error(487);
        if (flags & Reserve)
            first &= ~(Granularity / Page - 1);
        if (end > dense_limit() || (!!virtual_pages[first].owner == !!(flags & Reserve)) ||
            end > region_end(first, 0))
            return error(487);
    }
    for (unsigned i = first; i < end; i++) {
        VirtualPage *p = &virtual_pages[i];
        if (flags & Reserve) {
            p->owner = first + 1;
            p->initial = protect;
        }
        if ((flags & Commit) && !p->protect) {
            memset(private_bytes + i * Page, 0, Page);
            p->protect = protect;
        }
    }
    return VIRTUAL_BASE + first * Page;
}
static int free_pages(u64 addr, u64 bytes, u32 how) {
    if (sparse_address(addr))
        return free_sparse(addr, bytes, how);
    u64 off = addr - VIRTUAL_BASE;
    if (off >= private_pages * Page)
        return error(487);
    unsigned first = off / Page, end;
    if ((how != Decommit && how != Release) || (how == Release && bytes))
        return error(87);
    if (!virtual_pages[first].owner)
        return error(487);
    if (!bytes) {
        if (off % Page || virtual_pages[first].owner != first + 1)
            return error(487);
        end = region_end(first, 0);
    } else if (!page_span(addr, bytes, &first, &end) || end > region_end(first, 0))
        return error(487);
    for (unsigned i = first; i < end; i++) {
        if (how == Release)
            virtual_pages[i] = (VirtualPage){0};
        else
            virtual_pages[i].protect = 0;
    }
    return 1;
}
// Only writable, non-code sections of an admitted private PE may be
// changed. Never give the guest write access to headers, read-only
// metadata, system gates or code. All pages belong to one allocation.
static int protect_image(u64 addr, u64 bytes, u32 protect, u64 old) {
    Module *m = module_at(addr);
    if (!m || m->va >= SYSTEM_START || !bytes || addr - m->va >= m->extent ||
        bytes > m->extent - (addr - m->va))
        return error(487);
    if (protect != 2 && protect != 4)
        return error(50);
    unsigned first = (addr - m->va) / Page;
    unsigned end = (addr - m->va + bytes + Page - 1) / Page;
    if (end > ImageSpanLimit / Page)
        return error(487);
    for (unsigned i = first; i < end; i++) {
        unsigned mode = image_mode(m, i);
        if (!mode)
            return error(487);
        if (mode != (R | W))
            return error(AccessDenied);
    }
    unsigned slot = 0;
    if (m != &exe) {
        while (slot < library_count && &libraries[slot] != m)
            slot++;
        if (slot == library_count)
            return error(487);
        slot++;
    }
    save(old, 4, (mapped_mode(m, first) & W) ? 4 : 2);
    m->read_only = locked_pages[slot];
    for (unsigned i = first; i < end; i++) {
        u8 bit = 1u << (i % 8);
        if (protect == 2)
            m->read_only[i / 8] |= bit;
        else
            m->read_only[i / 8] &= ~bit;
    }
    return 1;
}
static int protect_pages(u64 addr, u64 bytes, u32 protect, u64 old) {
    unsigned first, end;
    if (!old || !allowed_protection(protect))
        return error(87);
    if (sparse_address(addr))
        return protect_sparse(addr, bytes, protect, old);
    if (!page_span(addr, bytes, &first, &end))
        return protect_image(addr, bytes, protect, old);
    if (end > region_end(first, 0))
        return error(487);
    for (unsigned i = first; i < end; i++)
        if (!virtual_pages[i].protect) {
            // A reserved page in the span rejects the entire change. Both
            // comparison builds write PAGE_NOACCESS to the out parameter.
            save(old, 4, 1);
            return error(487);
        }
    save(old, 4, virtual_pages[first].protect);
    for (unsigned i = first; i < end; i++)
        virtual_pages[i].protect = protect;
    return 1;
}
// Report only the guest's virtual layout. A region begins at the queried
// page, even if earlier pages in the allocation have the same attributes.
#define USER_END ((1ul << 47) - Granularity)
enum { MappedState = 0x40000, ImageState = 0x1000000 };
typedef struct {
    u64 page, allocation, end;
    u32 initial, state, protect, type;
} Query;
static void consider_range(Query *q, u64 base, u64 bytes, u32 protection, u32 type) {
    if (q->page < base) {
        if (q->end > base)
            q->end = base;
    } else if (q->page - base < bytes)
        *q = (Query){q->page, base, base + bytes, protection, Commit, protection, type};
}
static void query_image(Query *q, const Module *m) {
    if (!m->va)
        return;
    if (q->page < m->va) {
        if (q->end > m->va)
            q->end = m->va;
        return;
    }
    u64 first = (q->page - m->va) / Page;
    unsigned mode = mapped_mode(m, first);
    if (!mode)
        return;
    unsigned end = first + 1;
    while (mapped_mode(m, end) == mode) {
        if (!m->read_only && m->zero && end >= m->zero->first / Page && end < m->zero->end / Page)
            end = m->zero->end / Page;
        else
            end++;
    }
    // AllocationProtect describes the original image mapping, not a
    // permission used by the CPU. The loader has already rejected W+X.
    u32 protection = mode & X ? 32 : mode & W ? 4 : 2;
    *q = (Query){q->page, m->va, m->va + end * Page, 128, Commit, protection, ImageState};
}
static void query_allocations(Query *q) {
    if (q->end <= VIRTUAL_BASE || q->page >= VIRTUAL_BASE + private_pages * Page)
        return;
    unsigned first = q->page <= VIRTUAL_BASE ? 0 : (q->page - VIRTUAL_BASE) / Page;
    VirtualPage p = virtual_pages[first];
    if (!p.owner || q->page < VIRTUAL_BASE) {
        unsigned next = p.owner ? first : region_end(first, 0);
        if (next < private_pages)
            q->end = VIRTUAL_BASE + next * Page;
        return;
    }
    *q = (Query){q->page,
                 VIRTUAL_BASE + (p.owner - 1) * Page,
                 VIRTUAL_BASE + region_end(first, 1) * Page,
                 p.initial,
                 p.protect ? Commit : Reserve,
                 p.protect,
                 PrivateState};
}
static void query_sparse(Query *q) {
    if (q->end <= SPARSE_BASE || q->page >= SPARSE_BASE + SPARSE_SPAN)
        return;
    for (unsigned i = 0; i < SparseLimit; i++) {
        SparseRange *r = sparse_ranges + i;
        if (q->page < r->first) {
            if (q->end > r->first)
                q->end = r->first;
        } else if (q->page < r->end) {
            unsigned j = first_run(q->page);
            *q = (Query){q->page, r->first, r->end, r->initial, Reserve, 0, PrivateState};
            if (j < run_count) {
                const CommitRun *run = commit_runs + j;
                if (run->first <= q->page) {
                    q->state = Commit;
                    q->protect = run->protect;
                    if (run->end < q->end)
                        q->end = run->end;
                } else if (run->first < q->end)
                    q->end = run->first;
            }
            return;
        }
    }
}
static void query_stack(Query *q, unsigned index) {
    u64 start = stack_allocation(index);
    u64 floor = stack_floor(index);
    u64 guard = floor == start ? floor : floor - Page;
    if (q->page < start) {
        if (start < q->end)
            q->end = start;
    } else if (q->page < guard)
        *q = (Query){q->page, start, guard, 4, Reserve, 0, PrivateState};
    else if (q->page < floor)
        *q = (Query){q->page, start, floor, 4, Commit, 4 | GuardPage, PrivateState};
    else if (q->page < stack_top(index))
        *q = (Query){q->page, start, stack_top(index), 4, Commit, 4, PrivateState};
}
static u64 query_pages(u64 addr, u64 out, u64 length) {
    if (length < 48 || addr >= USER_END)
        return error(87);
    Query q = {.page = addr & ~(u64)(Page - 1), .end = USER_END, .state = FreeState};
    if (shared_user)
        consider_range(&q, SHARED_USER, Page, 2, PrivateState);
    query_image(&q, &exe);
    for (unsigned i = 0; i < library_count; i++)
        query_image(&q, &libraries[i]);
    for (unsigned i = 1; i < SystemLimit; i++)
        query_image(&q, &systems[i]);
    for (unsigned i = 0; i < thread_count; i++) {
        if (thread_memory & (1u << i))
            query_stack(&q, i);
        // The main environment also contains the process-wide PEB.
        if (!i || (thread_memory & (1u << i)))
            consider_range(&q, TEB_AT(i), sizeof environment, 4, PrivateState);
    }
    if (loader_bytes)
        consider_range(&q, LOADER_DATA, LoaderSpan, 4, PrivateState);
    if (var_size)
        consider_range(&q, VARIABLES, Page, 4, PrivateState);
    if (class_menu_page)
        consider_range(&q, CLASS_MENUS, Page, 2, PrivateState);
    for (unsigned i = 0; i < com_pages; ++i) {
        consider_range(&q, COM_TABLE + i * ComStride, Page, 2, PrivateState);
        consider_range(&q, COM_CODE + i * ComStride, Page, 0x20, PrivateState);
    }
    consider_range(&q, HEAP_BASE, heap_capacity, 4, PrivateState);
    if (incoming_bytes)
        consider_range(&q, WINDOW_INPUT, Page, 2, PrivateState);
    for (unsigned i = 0; i < ViewCount; i++)
        if (mappings[i].length)
            consider_range(&q, VIEW_BASE + i * ViewStep,
                           (mappings[i].length + Page - 1) & ~(Page - 1u),
                           mappings[i].rights & W ? 4 : 2, MappedState);
    for (unsigned i = 0; i < BitmapCount; i++)
        if (bitmaps[i].id && bitmaps[i].dib)
            consider_range(&q, DIB_ADDRESS(i), bitmaps[i].committed, 4, PrivateState);
    query_allocations(&q);
    query_sparse(&q);
    u8 *info = access_at(out, 48, W);
    memset(info, 0, 48);
    encode(info, 8, q.page);
    encode(info + 8, 8, q.allocation);
    encode(info + 16, 4, q.initial);
    encode(info + 24, 8, q.end - q.page);
    encode(info + 32, 4, q.state);
    encode(info + 36, 4, q.protect);
    encode(info + 40, 4, q.type);
    return 48;
}
#include "nativememory.h"
static u64 virtual_api(unsigned id, const u64 *a) {
    if (id == ApiVirtualAllocEx || id == ApiVirtualFreeEx || id == ApiVirtualProtectEx ||
        id == ApiVirtualQueryEx) {
        if (a[0] != ~0ul)
            return error(InvalidHandle);
        a++;
    }
    switch (id) {
    case ApiVirtualAllocEx:
    case ApiVirtualAlloc:
        return allocate_pages(a[0], a[1], a[2], a[3]);
    case ApiVirtualFreeEx:
    case ApiVirtualFree:
        return free_pages(a[0], a[1], a[2]);
    case ApiVirtualProtectEx:
    case ApiVirtualProtect:
        return protect_pages(a[0], a[1], a[2], a[3]);
    case ApiVirtualQueryEx:
    case ApiVirtualQuery:
        return query_pages(a[0], a[1], a[2]);
    case ApiGetCurrentProcess:
        return ~0ul; // current-process pseudo-handle
    case ApiFlushInstructionCache:
        // Instructions are fetched afresh on each step. There are no host
        // code blocks to invalidate. Only our current guest is addressable.
        if (a[0] != ~0ul)
            return error(InvalidHandle);
        if (!a[1] && !a[2])
            return 1;
        if (sparse_address(a[1]))
            return sparse_permissions(a[1], a[2], X, 0, 0) ? 1 : error(487);
        if (!virtual_access(a[1] - VIRTUAL_BASE, a[2], X))
            return error(487);
        return 1;
    default:
        fail("unknown virtual memory API", id);
    }
}
