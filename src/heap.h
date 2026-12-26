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
static Block *allocate(u64 bytes, unsigned kind) {
    if (bytes > HeapBytes || block_count == MaxBlocks)
        return 0;
    u32 span = rounded(bytes), off = 0;
    unsigned i = 0;
    for (; i < block_count; i++) {
        if (span <= blocks[i].offset - off)
            break;
        off = blocks[i].offset + blocks[i].span;
    }
    if (span > HeapBytes - off)
        return 0;
    u64 handle = HEAP_BASE + off;
    if (kind == GlobalMovable) {
        handle = next_movable;
        next_movable += 16;
    }
    Block *b = blocks + i;
    if (i < block_count)
        memmove(b + 1, b, (block_count - i) * sizeof *b);
    *b = (Block){.handle = handle, .offset = off, .size = bytes, .span = span, .kind = kind};
    block_count++;
    // Even an allocation without a zero-fill flag cannot expose old data.
    memset(pool + off, 0, span);
    return b;
}
static void discard(Block *b) {
    unsigned i = b - blocks;
    if (i + 1 < block_count)
        memmove(b, b + 1, (block_count - i - 1) * sizeof *b);
    block_count--;
}
static u64 resize_heap(Block *b, u64 bytes, u32 flags) {
    if (bytes > HeapBytes)
        return 0;
    u32 span = rounded(bytes);
    u32 limit = (b + 1 == blocks + block_count) ? HeapBytes : (b + 1)->offset;
    if (span <= limit - b->offset) {
        if (bytes > b->size)
            memset(pool + b->offset + b->size, 0, bytes - b->size);
        b->size = bytes;
        b->span = span;
        return b->handle;
    }
    if (flags & 16)
        return 0;
    u64 old = b->handle;
    Block *copy = allocate(bytes, PlainHeap);
    if (!copy)
        return 0;
    // An insertion may have shifted every later descriptor.
    b = by_handle(old);
    u64 result = copy->handle;
    memcpy(pool + copy->offset, pool + b->offset, b->size);
    discard(b);
    return result;
}
static int global_memory(Block *b) {
    return b && (b->kind == GlobalFixed || b->kind == GlobalMovable);
}
static u64 heap_api(unsigned id, const u64 *a) {
    u32 flags = a[1];
    switch (id) {
    case ApiGetProcessHeap:
        return PROCESS_HEAP;
    case ApiHeapAlloc: {
        if (a[0] != PROCESS_HEAP || (flags & ~8u))
            fail("HeapAlloc options", flags);
        Block *b = allocate(a[2], PlainHeap);
        return b ? b->handle : 0;
    }
    case ApiHeapReAlloc:
    case ApiHeapSize:
    case ApiHeapFree: {
        if (a[0] != PROCESS_HEAP || (flags & ~(id == ApiHeapReAlloc ? 24u : 0u)))
            fail("heap options", flags);
        Block *b = by_handle(a[2]);
        if (!b || b->kind != PlainHeap) {
            if (id == ApiHeapSize)
                return ~0ul;
            return id == ApiHeapFree ? error(87) : 0;
        }
        if (id == ApiHeapSize)
            return b->size;
        if (id == ApiHeapReAlloc)
            return resize_heap(b, a[3], flags);
        discard(b);
        return 1;
    }
    case ApiGlobalAlloc: {
        if ((u32)a[0] & ~0x42u)
            fail("GlobalAlloc flags", a[0]);
        Block *b = allocate(a[1], (a[0] & 2) ? GlobalMovable : GlobalFixed);
        return b ? b->handle : error(8);
    }
    case ApiGlobalHandle: {
        Block *b = containing(a[0] - HEAP_BASE);
        return global_memory(b) && address_of(b) == a[0] ? b->handle : error(InvalidHandle);
    }
    }
    Block *b = by_handle(a[0]);
    if (!global_memory(b)) {
        error(InvalidHandle);
        if (id == ApiGlobalFlags)
            return 0x8000;
        return id == ApiGlobalFree ? a[0] : 0;
    }
    int movable = b->kind == GlobalMovable;
    switch (id) {
    case ApiGlobalSize:
        return b->size;
    case ApiGlobalFlags:
        return b->locks | (movable && !b->size ? 0x4000u : 0);
    case ApiGlobalLock:
        if (movable) {
            if (!b->size)
                return error(157);
            if (b->locks == 255)
                return error(212);
            b->locks++;
        }
        return address_of(b);
    case ApiGlobalUnlock:
        if (!movable)
            return 1;
        if (!b->locks)
            return error(158);
        return --b->locks ? 1 : error(0);
    case ApiGlobalFree:
        if (b->owned) {
            error(AccessDenied);
            return a[0];
        }
        discard(b);
        return 0;
    default:
        fail("unknown heap API", id);
    }
}
