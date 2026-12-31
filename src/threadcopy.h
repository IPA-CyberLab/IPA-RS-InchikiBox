// The scheduler retains each slot through thread exit. Duplicates hold a
// slot number, never a guest-stack pointer or a broker capability. Leave the
// next range (inactive console buffers) untouched and never wrap a tag.
enum {
    ThreadCopyBase = 0x60100,
    ThreadCopyEnd = 0x61000,
    ThreadSuspend = 2,
    ThreadReadContext = 8,
    ThreadWriteContext = 16,
    ThreadSetInfo = 32,
    ThreadQueryInfo = 64,
    ThreadSetLimited = 0x400,
    ThreadQueryLimited = 0x800,
    ThreadAllAccess = 0x1fffff
};
_Static_assert(ThreadHandle + ThreadLimit * 4 <= ThreadCopyBase, "thread handle ranges");
typedef struct {
    u32 handle, rights, flags, slot;
} ThreadCopy;
static ThreadCopy thread_copies[OpenCount];
static unsigned next_thread_copy;
static int thread_handle_range(u64 h) {
    return (h >= ThreadHandle && h < ThreadHandle + 4 * ThreadLimit) ||
           (h >= ThreadCopyBase && h < ThreadCopyEnd);
}
static ThreadCopy *thread_copy(u64 h) {
    if (h < ThreadCopyBase || h >= ThreadCopyEnd || (h & 3))
        return 0;
    ThreadCopy *entry = &thread_copies[((h - ThreadCopyBase) / 4) % OpenCount];
    return entry->handle == h && entry->slot && entry->slot <= thread_count ? entry : 0;
}
static GuestThread *thread_object(u64 handle) {
    if (handle >= ThreadCopyBase) {
        ThreadCopy *copy = thread_copy(handle);
        return copy ? threads + copy->slot - 1 : 0;
    }
    if (handle <= ThreadHandle || (handle - ThreadHandle) % 4 ||
        (handle - ThreadHandle) / 4 >= thread_count)
        return 0;
    GuestThread *t = &threads[(handle - ThreadHandle) / 4];
    return t->open ? t : 0;
}
// Call only after resolving a live primary, pseudo or duplicate handle.
static int thread_permits(u64 h, u32 mask) {
    if (h == ~1ul || h < ThreadCopyBase)
        return 1;
    ThreadCopy *copy = thread_copy(h);
    return copy && (copy->rights & mask) == mask;
}
#include "threadnames.h"
static int thread_identifiable(unsigned slot) {
    if (threads[slot].state != Terminated || threads[slot].open)
        return 1;
    for (unsigned i = 0; i < OpenCount; ++i)
        if (thread_copies[i].slot == slot + 1)
            return 1;
    return 0;
}
static void release_thread_name(GuestThread *t) {
    if (t->description && !thread_identifiable(t - threads)) {
        discard(thread_name_block(t));
        t->description = 0;
    }
}
static u64 thread_attributes(const u64 *a, int set) {
    GuestThread *t = thread_object(a[0]);
    if (!t)
        return error(6);
    ThreadCopy *copy = thread_copy(a[0]);
    u32 *flags = copy ? &copy->flags : &t->handle_flags;
    if (set) {
        u32 mask = a[1], value = a[2];
        if (mask & ~(Inheritable | ProtectClose))
            return error(87);
        if (mask & value & Inheritable)
            return error(50);
        *flags = (*flags & ~mask) | (mask & value);
    } else {
        if (!a[1])
            return error(87);
        save(a[1], 4, *flags);
    }
    return 1;
}
static u64 close_thread(u64 h) {
    GuestThread *t = thread_object(h);
    if (!t)
        return error(6);
    ThreadCopy *copy = thread_copy(h);
    if ((copy ? copy->flags : t->handle_flags) & ProtectClose)
        return error(6);
    if (copy)
        copy->slot = 0;
    else
        t->open = 0;
    release_thread_name(t);
    return 1;
}
static u32 issue_thread_copy(unsigned slot, u32 rights) {
    for (unsigned n = 0; n < OpenCount; n++) {
        unsigned i = next_thread_copy++ % OpenCount;
        ThreadCopy *copy = &thread_copies[i];
        if (copy->slot)
            continue;
        u32 tag = copy->handle ? copy->handle + 4 * OpenCount : ThreadCopyBase + 4 * i;
        if (tag >= ThreadCopyEnd)
            continue;
        *copy = (ThreadCopy){.slot = slot + 1, .handle = tag, .rights = rights};
        return tag;
    }
    return 0;
}
static u32 thread_access_mask(u32 rights) {
    if (rights & ThreadQueryInfo)
        rights |= ThreadQueryLimited;
    if (rights & ThreadSetInfo)
        rights |= ThreadSetLimited;
    return rights;
}
static u64 open_thread(u32 rights, u32 inherit, u32 id) {
    // Only IDs belonging to this worker can select a scheduler slot. A
    // local handle cannot be inherited by a newly created PE process.
    if (inherit || (rights & ~ThreadAllAccess))
        return error(50);
    for (unsigned i = 0; i < thread_count; ++i) {
        if (thread_id(i) != id || !thread_identifiable(i))
            continue;
        if (!rights)
            return error(5);
        u32 h = issue_thread_copy(i, thread_access_mask(rights));
        return h ? h : error(4);
    }
    return error(87);
}
static u64 duplicate_thread(const u64 *a) {
    u64 h = a[1];
    GuestThread *t = h == ~1ul ? threads + running : thread_object(h);
    if (!t)
        return error(6);
    if ((u32)a[5])
        return error(50); // local aliases cannot be inherited by another worker
    ThreadCopy *src = thread_copy(h);
    u32 allowed = src ? src->rights : ThreadAllAccess;
    u32 rights = (a[6] & 2) ? allowed : (u32)a[4];
    rights = thread_access_mask(rights);
    u32 result = 0;
    if (!(rights & ~allowed))
        result = issue_thread_copy(t - threads, rights);
    if ((a[6] & 1) && h != ~1ul && !((src ? src->flags : t->handle_flags) & ProtectClose))
        close_thread(h);
    if (!result)
        return error(rights & ~allowed ? 5 : 4);
    save(a[3], 8, result);
    return 1;
}
