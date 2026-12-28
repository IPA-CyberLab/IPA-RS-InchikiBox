// Address-ordered first fit. The allocator metadata never lives in guest
// memory. Handles for movable allocations stay distinct from data pointers.
static u64 next_movable = MOVABLE_BASE;
static u32 rounded(u32 size) {
    return size ? (size + 15u) & ~15u : 16;
}
static u64 address_of(const Block *b) {
    return HEAP_BASE + b->offset;
}
static Block *by_handle(u64 handle) {
    if (handle - MOVABLE_BASE < next_movable - MOVABLE_BASE) {
        for (unsigned i = 0; i < block_count; i++)
            if (blocks[i].handle == handle)
                return &blocks[i];
        return 0;
    }
    Block *b = containing(handle - HEAP_BASE);
    return b && b->handle == handle ? b : 0;
}
// Private heaps share this worker's physical storage limit. Slot zero also
// accounts for internal allocations, which cannot be freed via HeapFree.
enum { HeapSlots = 16 };
typedef struct {
    u64 handle;
    u32 limit, used;
} Heap;
static Heap heaps[HeapSlots] = {{PROCESS_HEAP, HeapBytes, 0}};
static u64 next_private_heap = STACK + 0x200000000ul;
static Heap *heap_lookup(u64 handle) {
    if (handle)
        for (unsigned i = 0; i < HeapSlots; i++)
            if (heaps[i].handle == handle)
                return &heaps[i];
    return 0;
}
static Block *heap_allocate(Heap *h, u64 bytes, unsigned kind, u32 replaced) {
    if (bytes > heap_capacity || block_count == MaxBlocks)
        return 0;
    u32 span = rounded(bytes), off = 0;
    if (span > h->limit - h->used + replaced)
        return 0;
    unsigned i = 0;
    for (; i < block_count; i++) {
        if (span <= blocks[i].offset - off)
            break;
        off = blocks[i].offset + blocks[i].span;
    }
    if (span > heap_capacity - off)
        return 0;
    u64 handle = HEAP_BASE + off;
    if (kind == GlobalMovable || kind == LocalMovable) {
        if (next_movable >= WINDOW_INPUT)
            return 0;
        handle = next_movable;
        next_movable += 16;
    }
    Block *b = blocks + i;
    if (i < block_count)
        memmove(b + 1, b, (block_count - i) * sizeof *b);
    *b = (Block){.handle = handle,
                 .offset = off,
                 .size = bytes,
                 .span = span,
                 .kind = kind,
                 .heap = h - heaps};
    h->used += span;
    block_count++;
    // Even an allocation without a zero-fill flag cannot expose old data.
    memset(pool + off, 0, span);
    return b;
}
static Block *allocate(u64 bytes, unsigned kind) {
    return heap_allocate(heaps, bytes, kind, 0);
}
static void discard(Block *b) {
    heaps[b->heap].used -= b->span;
    unsigned i = b - blocks;
    if (i + 1 < block_count)
        memmove(b, b + 1, (block_count - i - 1) * sizeof *b);
    block_count--;
}
static u64 resize_heap(Block *b, u64 bytes, u32 flags) {
    if (bytes > heap_capacity)
        return 0;
    u32 span = rounded(bytes);
    Heap *h = &heaps[b->heap];
    if (span > h->limit - h->used + b->span)
        return 0;
    u32 limit = (b + 1 == blocks + block_count) ? heap_capacity : (b + 1)->offset;
    if (span <= limit - b->offset) {
        if (bytes > b->size)
            memset(pool + b->offset + b->size, 0, bytes - b->size);
        h->used = h->used - b->span + span;
        b->size = bytes;
        b->span = span;
        return b->handle;
    }
    if (flags & 16)
        return 0;
    u64 old = b->handle;
    Block *copy = heap_allocate(h, bytes, PlainHeap, b->span);
    if (!copy)
        return 0;
    // An insertion may have shifted every later descriptor.
    b = by_handle(old);
    copy->kind = b->kind;
    copy->locks = b->locks;
    if (b->kind == GlobalMovable || b->kind == LocalMovable)
        copy->handle = old;
    u64 result = copy->handle;
    memcpy(pool + copy->offset, pool + b->offset, b->size);
    discard(b);
    return result;
}
// A kernel handle is never constructed here. The public values are opaque
// guest tokens. Destruction invalidates every allocation before slot reuse.
static u64 heap_create(u32 flags, u64 initial, u64 maximum, int native) {
    if (flags & ~1u)
        return native ? 0 : error(50);
    if (maximum && initial > maximum)
        return native ? 0 : error(87);
    if (initial > heap_capacity || maximum > heap_capacity)
        return native ? 0 : error(8);
    unsigned cap = maximum ? (maximum + Page - 1) & ~(u64)(Page - 1) : heap_capacity;
    for (unsigned i = 1; i < HeapSlots; i++) {
        if (heaps[i].handle)
            continue;
        u64 token = next_private_heap;
        if (token >= GATE)
            break;
        next_private_heap += 16;
        heaps[i] = (Heap){token, cap, 0};
        return token;
    }
    return native ? 0 : error(8);
}
static u64 heap_destroy(u64 handle, int native) {
    Heap *h = heap_lookup(handle);
    if (!h || h == heaps)
        return native ? handle : error(87);
    for (unsigned i = block_count; i; i--)
        if (blocks[i - 1].heap == h - heaps)
            discard(&blocks[i - 1]);
    *h = (Heap){0};
    return native ? 0 : 1;
}
static unsigned heap_list(unsigned cap, u64 dest) {
    u64 handles[HeapSlots];
    unsigned count = 0;
    for (unsigned i = 0; i < HeapSlots; i++)
        if (heaps[i].handle)
            handles[count++] = heaps[i].handle;
    if (cap > count)
        cap = count;
    if (cap) {
        u8 *out = access_at(dest, 8 * cap, W);
        for (unsigned i = 0; i < cap; i++)
            encode(out + 8 * i, 8, handles[i]);
    }
    return count;
}
static int heap_valid(Heap *h, u64 ptr) {
    u32 end = 0, used = 0;
    int seen = !ptr;
    for (unsigned i = 0; i < block_count; i++) {
        Block *b = &blocks[i];
        if (b->offset < end || b->offset > heap_capacity || (b->offset & 15) ||
            b->size > heap_capacity || b->span != rounded(b->size) ||
            b->span > heap_capacity - b->offset || b->heap >= HeapSlots || !heaps[b->heap].handle)
            return 0;
        end = b->offset + b->span;
        if (b->heap != h - heaps)
            continue;
        if (b->kind == PlainHeap && b->handle != address_of(b))
            return 0;
        if (b->kind != PlainHeap && b->heap)
            return 0;
        if (b->kind == PlainHeap && b->handle == ptr)
            seen = 1;
        used += b->span;
    }
    return seen && used == h->used && used <= h->limit;
}
static u64 heap_operation(unsigned id, const u64 *a) {
    Heap *h = heap_lookup(a[0]);
    u32 mask = 1, flags = a[1];
    int size = id == ApiHeapSize || id == ApiRtlSizeHeap;
    int alloc = id == ApiHeapAlloc || id == ApiRtlAllocateHeap;
    int resize = id == ApiHeapReAlloc || id == ApiRtlReAllocateHeap;
    if (alloc || resize)
        mask |= 8;
    if (resize)
        mask |= 16;
    if (flags & ~mask)
        fail("unsupported heap options", flags);
    if (!h) {
        if (size)
            return ~0ul;
        if (id == ApiHeapFree)
            return error(87);
        return 0;
    }
    if (alloc) {
        Block *b = heap_allocate(h, a[2], PlainHeap, 0);
        return b ? b->handle : 0;
    }
    if (id == ApiHeapValidate || id == ApiRtlValidateHeap)
        return heap_valid(h, a[2]);
    Block *b = by_handle(a[2]);
    if (!b || b->kind != PlainHeap || b->heap != h - heaps) {
        if (size)
            return ~0ul;
        return id == ApiHeapFree ? error(87) : 0;
    }
    if (size)
        return b->size;
    if (resize)
        return resize_heap(b, a[3], flags);
    if (id == ApiHeapFree || id == ApiRtlFreeHeap) {
        discard(b);
        return 1;
    }
    fail("unknown heap operation", id);
}
// Local and global handles have related locking rules but separate owners.
// Only explicitly transferred global memory is eligible for the clipboard.
static u64 handle_memory(unsigned id, const u64 *a) {
    int local;
    switch (id) {
    case ApiLocalAlloc:
    case ApiLocalLock:
    case ApiLocalUnlock:
    case ApiLocalReAlloc:
    case ApiLocalFree:
    case ApiLocalFlags:
    case ApiLocalSize:
    case ApiLocalHandle:
        local = 1;
        break;
    default:
        local = 0;
    }
    unsigned fixed = local ? LocalFixed : GlobalFixed;
    unsigned move = local ? LocalMovable : GlobalMovable;
    if (id == ApiGlobalAlloc || id == ApiLocalAlloc) {
        if ((u32)a[0] & ~0x42u)
            return error(87);
        Block *b = allocate(a[1], a[0] & 2 ? move : fixed);
        return b ? b->handle : error(8);
    }
    if (id == ApiGlobalHandle || id == ApiLocalHandle) {
        Block *b = containing(a[0] - HEAP_BASE);
        return b && (b->kind == move || b->kind == fixed) && address_of(b) == a[0]
                   ? b->handle
                   : error(InvalidHandle);
    }
    Block *b = by_handle(a[0]);
    if (!b || (b->kind != fixed && b->kind != move)) {
        error(InvalidHandle);
        if (id == ApiGlobalFlags || id == ApiLocalFlags)
            return 0x8000;
        return id == ApiGlobalFree || id == ApiLocalFree ? a[0] : 0;
    }
    int movable = b->kind == move;
    switch (id) {
    case ApiGlobalReAlloc:
    case ApiLocalReAlloc: {
        if (b->owned)
            return error(AccessDenied);
        u32 flags = a[2];
        if (flags & ~0x42u)
            return error(87);
        int may_move = (flags & 2) || (movable && !b->locks);
        u64 result = resize_heap(b, a[1], may_move ? 0 : 16);
        return result ? result : error(8);
    }
    case ApiLocalSize:
    case ApiGlobalSize:
        return b->size;
    case ApiLocalFlags:
    case ApiGlobalFlags:
        return b->locks | (movable && !b->size ? 0x4000u : 0);
    case ApiLocalLock:
    case ApiGlobalLock:
        if (movable) {
            if (!b->size)
                return error(157);
            if (b->locks == 255)
                return error(212);
            b->locks++;
        }
        return address_of(b);
    case ApiLocalUnlock:
    case ApiGlobalUnlock:
        if (!movable)
            return local ? error(158) : 1;
        if (!b->locks)
            return error(158);
        return --b->locks ? 1 : error(0);
    case ApiLocalFree:
    case ApiGlobalFree:
        if (b->owned) {
            error(AccessDenied);
            return a[0];
        }
        discard(b);
        return 0;
    default:
        fail("unknown memory handle API", id);
    }
}
static u64 heap_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiGetProcessHeap:
        return PROCESS_HEAP;
    case ApiHeapCreate:
        return heap_create(a[0], a[1], a[2], 0);
    case ApiRtlCreateHeap:
        if (!(a[0] & 2) || a[1] || a[2] > heap_capacity || a[4] || a[5])
            return 0;
        return heap_create((u32)a[0] & ~2u, a[3], 0, 1);
    case ApiHeapDestroy:
    case ApiRtlDestroyHeap:
        return heap_destroy(a[0], id == ApiRtlDestroyHeap);
    case ApiGetProcessHeaps:
    case ApiRtlGetProcessHeaps:
        return heap_list(a[0], a[1]);
    case ApiRtlAllocateHeap:
    case ApiRtlReAllocateHeap:
    case ApiRtlSizeHeap:
    case ApiRtlFreeHeap:
    case ApiRtlValidateHeap:
    case ApiHeapAlloc:
    case ApiHeapReAlloc:
    case ApiHeapSize:
    case ApiHeapFree:
    case ApiHeapValidate:
        return heap_operation(id, a);
    default:
        return handle_memory(id, a);
    }
}
