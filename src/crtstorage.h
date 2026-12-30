// The two CRTs own disjoint allocation kinds and error slots. Retries
// must never reuse a descriptor after a callback or heap insertion.
static u64 crt_memory_error(int legacy) {
    return legacy ? crt_error(12) : universal_error(12);
}
static u64 crt_duplicate(int legacy, u64 input, unsigned width) {
    if (!input)
        return 0;
    u64 n = crt_length(input, width, HeapBytes / width);
    if (n == HeapBytes / width)
        return crt_memory_error(legacy);
    u64 size = (n + 1) * width, address;
    if (legacy) {
        Block *b = allocate(size, CrtAllocation);
        if (!b)
            return crt_error(12);
        address = address_of(b);
    } else {
        address = universal_new(size);
        if (!address)
            return 0;
    }
    return crt_transfer(Apimemcpy, address, input, size);
}
static u64 crt_storage_api(unsigned id, const u64 *a) {
    int legacy = services[id].module == Msvcrt;
    u64 slots = legacy ? crt_errno_address() : universal_errors();
    switch (id) {
    case ApiOldDoserrno:
        return slots + 4;
    case ApiOldGetDoserrno:
        if (!a[0])
            return 22;
        save(a[0], 4, load(slots + 4, 4));
        return 0;
    case ApiOldSetDoserrno:
        save(slots + 4, 4, a[0]);
        return 0;
    case Api_strdup:
    case ApiOldStrdup:
        return crt_duplicate(legacy, a[0], 1);
    case Api_wcsdup:
    case ApiOldWcsdup:
        return crt_duplicate(legacy, a[0], 2);
    case Api_msize:
    case ApiOldMsize:
    case Api_expand:
    case ApiOldExpand: {
        int query = id == Api_msize || id == ApiOldMsize;
        if (!a[0]) {
            crt_bad_argument(legacy, 22);
            return query ? ~0ul : 0;
        }
        Block *b = by_handle(a[0]);
        if (!b || b->kind != (legacy ? CrtAllocation : UcrtAllocation))
            fail("invalid CRT allocation for size operation", a[0]);
        if (query)
            return b->size;
        // HEAP_REALLOC_IN_PLACE_ONLY. A failed request cannot move the
        // old object, invalidate its address, or change its size.
        u64 result = resize_heap(b, a[1] ? a[1] : 1, 16);
        return result ? result : crt_memory_error(legacy);
    }
    default:
        fail("unknown CRT storage service", id);
    }
}
