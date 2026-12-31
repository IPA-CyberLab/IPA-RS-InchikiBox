// Thread descriptions are copied UTF-16, not aliases of the caller's
// buffer or part of the transient guest stack. Thread slots survive exit.
static Block *thread_name_block(const GuestThread *t) {
    if (!t->description)
        return 0;
    Block *b = by_handle(t->description);
    if (!b || b->kind != ThreadNameStorage)
        fail("thread description storage", t->description);
    return b;
}
static u32 set_thread_name(GuestThread *t, u64 value) {
    if (!value)
        return 0x80070057u;
    u32 bytes = 0;
    // Counted native strings use 16-bit byte lengths. Leave space for
    // the trailing UTF-16 null, including at the maximum allowed size.
    while (load(value + bytes, 2)) {
        if (bytes == 65532)
            return 0x80070057u;
        bytes += 2;
    }
    u64 next = 0;
    if (bytes) {
        Block *b = allocate(bytes + 2, ThreadNameStorage);
        if (!b)
            return 0x8007000eu;
        next = b->handle;
        for (u32 i = 0; i < bytes; i += 2)
            encode(pool + b->offset + i, 2, load(value + i, 2));
    }
    // Allocation may shift block descriptors. Resolve the old handle only
    // after the copy succeeded, preserving the prior name on allocation failure.
    Block *old = thread_name_block(t);
    if (old)
        discard(old);
    t->description = next;
    return 0;
}
static u32 get_thread_name(const GuestThread *t, u64 out) {
    Block *source = thread_name_block(t);
    u32 bytes = source ? source->size : 2;
    u32 offset = source ? source->offset : 0;
    Block *copy = allocate(bytes, LocalFixed);
    if (!copy)
        return 0x8007000eu;
    if (t->description)
        memcpy(pool + copy->offset, pool + offset, bytes);
    save(out, 8, copy->handle);
    return 0;
}
static u32 thread_description(unsigned id, u64 handle, u64 arg) {
    int set = id == ApiSetThreadDescription;
    if (!set) {
        if (!arg)
            return 0x80004003u;
        save(arg, 8, 0);
    }
    GuestThread *t = handle == ~1ul ? threads + running : thread_object(handle);
    if (!t)
        return 0x80070006u;
    if (!thread_permits(handle, set ? ThreadSetLimited : ThreadQueryLimited))
        return 0x80070005u;
    return set ? set_thread_name(t, arg) : get_thread_name(t, arg);
}
