#include "ntstatus.h"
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
        return NtBadParameter;
    u32 bytes = 0;
    // Counted native strings use 16-bit byte lengths. Leave space for
    // the trailing UTF-16 null, including at the maximum allowed size.
    while (load(value + bytes, 2)) {
        if (bytes == 65532)
            return NtBadParameter;
        bytes += 2;
    }
    u64 next = 0;
    if (bytes) {
        Block *b = allocate(bytes + 2, ThreadNameStorage);
        if (!b)
            return NtNoMemory;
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
        return NtNoMemory;
    if (t->description)
        memcpy(pool + copy->offset, pool + offset, bytes);
    save(out, 8, copy->handle);
    return 0;
}
static u32 thread_name_status(unsigned id, u64 handle, u64 arg) {
    int set = id == ApiSetThreadDescription;
    if (!set) {
        if (!arg)
            return NtFault;
        save(arg, 8, 0);
    }
    GuestThread *t = handle == ~1ul ? threads + running : thread_object(handle);
    if (!t) {
        if (handle == ~0ul)
            return NtTypeMismatch;
        if (object_number(handle))
            return NtUnsupported;
        return NtBadHandle;
    }
    if (!thread_permits(handle, set ? ThreadSetLimited : ThreadQueryLimited))
        return NtAccessDenied;
    return set ? set_thread_name(t, arg) : get_thread_name(t, arg);
}
static u32 thread_description(unsigned id, u64 handle, u64 arg) {
    // These APIs expose HRESULT_FROM_NT, including the facility bit for
    // STATUS_SUCCESS. They do not overwrite the caller's LastError.
    return 0x10000000u | thread_name_status(id, handle, arg);
}
