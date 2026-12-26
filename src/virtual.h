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
static int allowed_protection(u32 p) {
    return p == 1 || virtual_mode(p & ~GuardPage) != 0;
}
static unsigned region_end(unsigned first, int same_protect) {
    unsigned i = first + 1;
    while (i < VirtualPages && virtual_pages[i].owner == virtual_pages[first].owner &&
           (!same_protect || virtual_pages[i].protect == virtual_pages[first].protect))
        i++;
    return i;
}
static int page_span(u64 addr, u64 bytes, unsigned *begin, unsigned *end) {
    u64 off = addr - VIRTUAL_BASE;
    if (!bytes || off >= VirtualBytes || bytes > VirtualBytes - off)
        return 0;
    *begin = off / Page;
    *end = (off + bytes + Page - 1) / Page;
    return 1;
}
static u64 allocate_pages(u64 addr, u64 bytes, u32 flags, u32 protect) {
    if (!flags || (flags & ~(Commit | Reserve)) || !bytes || !allowed_protection(protect))
        return error(87);
    if (bytes > VirtualBytes)
        return error(8);
    unsigned first, end;
    if (!addr) {
        flags |= Reserve;
        unsigned pages = (bytes + Page - 1) / Page;
        for (first = 0; first + pages <= VirtualPages; first += Granularity / Page)
            if (!virtual_pages[first].owner && region_end(first, 0) >= first + pages)
                break;
        end = first + pages;
        if (end > VirtualPages)
            return error(8);
    } else {
        if (!page_span(addr, bytes, &first, &end))
            return error(487);
        if (flags & Reserve)
            first &= ~(Granularity / Page - 1);
        if ((!!virtual_pages[first].owner == !!(flags & Reserve)) || end > region_end(first, 0))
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
    u64 off = addr - VIRTUAL_BASE;
    if (off >= VirtualBytes)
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
static int protect_pages(u64 addr, u64 bytes, u32 protect, u64 old) {
    unsigned first, end;
    if (!old || !allowed_protection(protect))
        return error(87);
    if (!page_span(addr, bytes, &first, &end) || end > region_end(first, 0))
        return error(487);
    for (unsigned i = first; i < end; i++)
        if (!virtual_pages[i].protect)
            return error(487);
    save(old, 4, virtual_pages[first].protect);
    for (unsigned i = first; i < end; i++)
        virtual_pages[i].protect = protect;
    return 1;
}
static u64 query_pages(u64 addr, u64 out, u64 length) {
    if (addr - VIEW_BASE < VIEW_SPAN && length >= 48) {
        unsigned slot = (addr - VIEW_BASE) / ViewStep;
        GuestView *view = &mappings[slot];
        u64 base = VIEW_BASE + slot * ViewStep;
        if (addr - base >= view->length)
            return error(87);
        u8 *info = access_at(out, 48, W);
        memset(info, 0, 48);
        u32 protection = (view->rights & W) ? 4 : 2;
        encode(info, 8, base);
        encode(info + 8, 8, base);
        encode(info + 16, 4, protection);
        encode(info + 24, 8, Page);
        encode(info + 32, 4, Commit);
        encode(info + 36, 4, protection);
        encode(info + 40, 4, 0x40000); // MEM_MAPPED
        return 48;
    }
    u64 off = addr - VIRTUAL_BASE;
    if (off >= VirtualBytes || length < 48)
        return error(87);
    unsigned first = off / Page;
    VirtualPage p = virtual_pages[first];
    u8 *info = access_at(out, 48, W);
    memset(info, 0, 48);
    encode(info, 8, VIRTUAL_BASE + first * Page);
    if (p.owner) {
        encode(info + 8, 8, VIRTUAL_BASE + (p.owner - 1) * Page);
        encode(info + 16, 4, p.initial);
        encode(info + 40, 4, PrivateState);
    }
    encode(info + 24, 8, (region_end(first, 1) - first) * Page);
    encode(info + 32, 4, p.owner ? (p.protect ? Commit : Reserve) : FreeState);
    encode(info + 36, 4, p.protect);
    return 48;
}
static u64 virtual_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiVirtualAlloc:
        return allocate_pages(a[0], a[1], a[2], a[3]);
    case ApiVirtualFree:
        return free_pages(a[0], a[1], a[2]);
    case ApiVirtualProtect:
        return protect_pages(a[0], a[1], a[2], a[3]);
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
        if (!virtual_access(a[1] - VIRTUAL_BASE, a[2], X))
            return error(487);
        return 1;
    default:
        fail("unknown virtual memory API", id);
    }
}
