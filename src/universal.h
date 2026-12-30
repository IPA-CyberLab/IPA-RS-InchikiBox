// ucrtbase has independent per-thread error slots. The guest can modify
// these two integers. It never owns the metadata identifying the slots.
static u64 universal_errors(void) {
    GuestThread *t = &threads[running];
    if (!t->ucrt_errors) {
        Block *b = allocate(8, CrtStorage);
        if (!b)
            fail("UCRT thread storage exhausted", running);
        t->ucrt_errors = address_of(b);
    }
    return t->ucrt_errors;
}
static u64 universal_error(unsigned value) {
    save(universal_errors(), 4, value);
    return 0;
}
static Block *universal_block(u64 address) {
    Block *b = by_handle(address);
    if (!b || b->kind != UcrtAllocation)
        fail("invalid UCRT allocation", address);
    return b;
}
static u64 universal_new(u64 bytes) {
    // malloc(0) produces a distinct, releasable allocation.
    Block *b = allocate(bytes ? bytes : 1, UcrtAllocation);
    return b ? address_of(b) : universal_error(12);
}
static u64 universal_heap(unsigned id, const u64 *a) {
    if (id == ApiUcrtFree) {
        if (a[0])
            discard(universal_block(a[0]));
        return 0;
    }
    if (id == Api_msize)
        return universal_block(a[0])->size;
    // Reserve errno before consuming the last heap slot. Never keep a
    // Block pointer across an allocation that may move the descriptors.
    universal_errors();
    if (id == Api_strdup || id == Api_wcsdup) {
        unsigned width = id == Api_strdup ? 1 : 2;
        u64 units = crt_length(a[0], width, HeapBytes / width);
        if (units == HeapBytes / width)
            return universal_error(12);
        u64 bytes = (units + 1) * width;
        u64 text = universal_new(bytes);
        return text ? crt_transfer(Apimemcpy, text, a[0], bytes) : 0;
    }
    int resize = id == ApiUcrtRealloc || id == Api_recalloc;
    u64 bytes = a[resize ? 1 : 0];
    if (id == ApiUcrtCalloc || id == Api_recalloc) {
        u64 size = a[resize ? 2 : 1];
        if (bytes && size > HeapBytes / bytes)
            return universal_error(12);
        bytes *= size;
    }
    if (!resize || !a[0])
        return universal_new(bytes);
    Block *b = universal_block(a[0]);
    if (!bytes) {
        discard(b);
        return 0;
    }
    // The guest allocator zeroes all new bytes, including in-place growth.
    u64 p = resize_heap(b, bytes, 0);
    return p ? p : universal_error(12);
}
static u64 universal_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiUcrtErrno:
    case Api__doserrno:
        return universal_errors() + (id == Api__doserrno ? 4 : 0);
    case ApiUcrtGetErrno:
    case Api_get_doserrno:
        if (!a[0])
            return 22;
        save(a[0], 4, load(universal_errors() + (id == Api_get_doserrno ? 4 : 0), 4));
        return 0;
    case ApiUcrtSetErrno:
    case Api_set_doserrno:
        save(universal_errors() + (id == Api_set_doserrno ? 4 : 0), 4, a[0]);
        return 0;
    case ApiUcrtMalloc:
    case ApiUcrtCalloc:
    case ApiUcrtFree:
    case ApiUcrtRealloc:
    case Api_msize:
    case Api_recalloc:
    case Api_strdup:
    case Api_wcsdup:
        return universal_heap(id, a);
    default:
        fail("unsupported UCRT function", id);
    }
}
