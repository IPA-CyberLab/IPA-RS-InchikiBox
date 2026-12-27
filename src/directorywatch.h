// Changes are produced solely by successful volume operations. Each
// subscription belongs to an open file object, not to a handle number,
// path prefix string or host file descriptor.
enum {
    WatchSlots = 16,
    WatchFile = 1,
    WatchDir = 2,
    WatchAttrs = 4,
    WatchSize = 8,
    WatchWrite = 16,
    WatchAccess = 32,
    WatchCreated = 64,
    WatchMask = 127,
    WatchSubtree = 128,
    WatchShift = 8,
    WatchBlocking = 128, // low byte of submission flags, below WatchShift
    WatchRescan = 1022,
    WatchClosed = 0x10001,
    ActionAdded = 1,
    ActionRemoved = 2,
    ActionModified = 3,
    ActionBefore = 4,
    ActionAfter = 5
};
typedef struct {
    FileCursor *endpoint;
    u64 identity;
    u32 flags, capacity, used, last, overflow;
    u32 signal_only, additional;
    u8 data[FileBytes];
} DirectoryWatch;
// Storage is demand paged. Idle sessions use no report buffers.
static DirectoryWatch watches[WatchSlots];
static u32 watched;
static DirectoryWatch *watch_for(FileCursor *endpoint) {
    for (u32 mask = watched; mask; mask &= mask - 1) {
        DirectoryWatch *w = watches + __builtin_ctz(mask);
        if (w->endpoint == endpoint)
            return w;
    }
    return 0;
}
static u32 watch_begin(Handle *h, u32 capacity, u32 flags, int signal_only) {
    if (!h || !h->file)
        return 6;
    if (!h->file->directory)
        return 87;
    if (!(h->granted & 1))
        return 5;
    if (!(flags & ~WatchSubtree))
        return 87;
    if (flags & ~(WatchMask | WatchSubtree))
        return 50;
    if (capacity > FileBytes)
        return 50;
    DirectoryWatch *w = watch_for(h->cursor);
    if (w)
        // Re-issuing the read does not change the initial filter or
        // subtree choice. Independent opens can request other filters.
        return !signal_only && !w->signal_only ? 0 : 50;
    u32 slots = ((1u << WatchSlots) - 1) & ~watched;
    if (!slots)
        return 8;
    unsigned i = __builtin_ctz(slots);
    w = watches + i;
    w->endpoint = h->cursor;
    w->identity = h->file->identity;
    w->flags = flags;
    w->capacity = capacity;
    w->signal_only = signal_only;
    w->additional = 0;
    w->used = w->last = w->overflow = 0;
    watched |= 1u << i;
    return 0;
}
// A signaled handle stays signaled across waits. Coalesce further
// changes until FindNextChangeNotification acknowledges the current one.
static u32 watch_signal(unsigned owner, const Message *m) {
    if (m->n || m->b || m->c)
        return 87;
    Handle *h = lookup(owner, m->value);
    if (!h || !h->file || !h->file->directory || !h->cursor || !h->cursor->overlapped)
        return 6;
    if (m->op == ArmChange) {
        u32 err = watch_begin(h, 0, m->a, 1);
        if (!err)
            h->cursor->completed = 0;
        return err;
    }
    DirectoryWatch *w = watch_for(h->cursor);
    if (!w || !w->signal_only)
        return 6;
    if (m->a || !h->cursor->completed)
        return 87;
    h->cursor->completed = w->additional;
    w->additional = 0;
    return 0;
}
static void watch_end(FileCursor *endpoint) {
    DirectoryWatch *w = watch_for(endpoint);
    if (w) {
        watched &= ~(1u << (w - watches));
        w->endpoint = 0;
    }
}
static const Name *watch_root(u64 identity) {
    if (identity == volume_root_file.identity)
        return &volume_root_file.name;
    // The volume compacts after deletion. An array address would then
    // refer to another directory. A rename keeps the object's identity.
    for (unsigned i = 0; i < file_count; i++)
        if (files[i].identity == identity)
            return &files[i].name;
    return 0;
}
static const u16 *relative_watch_name(const Name *root, const Name *name, int tree) {
    if (!name || !root)
        return 0;
    unsigned n = units(root);
    if (n && (units(name) <= n || name->ch[n] != '\\' || !disk_prefix(root, name, n)))
        return 0;
    unsigned start = n ? n + 1 : 0;
    if (!name->ch[start] || (!tree && start != leaf_index(name)))
        return 0;
    return name->ch + start;
}
// A live read has its own output buffer. Only the queue *between*
// reads is limited to the capacity supplied in the first call.
static u32 watch_capacity(const DirectoryWatch *w) {
    u32 capacity = w->capacity;
    u64 first = ~0ul;
    for (unsigned owner = 0; owner < Clients; owner++)
        for (u32 mask = pipe_store->active[owner]; mask; mask &= mask - 1) {
            PendingPipe *pending = &pipe_store->pending[owner][__builtin_ctz(mask)];
            if (pending->endpoint == w->endpoint && pending->order < first) {
                first = pending->order;
                capacity = pending->wait.operation.n;
            }
        }
    return capacity;
}
static void append_change(DirectoryWatch *w, u32 action, const u16 *text) {
    unsigned length = 0;
    while (text[length])
        length++;
    unsigned begin = (w->used + 3u) & ~3u;
    unsigned end = begin + 12 + length * 2;
    // Never deliver half a rename or a truncated name. Notify the
    // consumer that it must enumerate after even one lost record.
    if (w->overflow || end > watch_capacity(w)) {
        w->overflow = 1;
        return;
    }
    if (begin) {
        encode(w->data + w->last, 4, begin - w->last);
        memset(w->data + w->used, 0, begin - w->used);
    }
    u8 *p = w->data + begin;
    encode(p, 4, 0);
    encode(p + 4, 4, action);
    encode(p + 8, 4, length * 2);
    for (unsigned k = 0; k < length; k++)
        encode(p + 12 + k * 2, 2, text[k]);
    w->last = begin;
    w->used = end;
}
static void watch_change(u32 filters, u32 action, const Name *old, const Name *next) {
    for (u32 mask = watched; mask; mask &= mask - 1) {
        DirectoryWatch *w = watches + __builtin_ctz(mask);
        if (!(filters & w->flags) || w->overflow)
            continue;
        const Name *root = watch_root(w->identity);
        const u16 *a = relative_watch_name(root, old, w->flags & WatchSubtree);
        const u16 *b = relative_watch_name(root, next, w->flags & WatchSubtree);
        if (w->signal_only) {
            if (a || b) {
                if (w->endpoint->completed)
                    w->additional = 1;
                w->endpoint->completed = 1;
            }
            continue;
        }
        if (action != ActionBefore) {
            if (a)
                append_change(w, action, a);
        } else if (a && b) {
            append_change(w, ActionBefore, a);
            append_change(w, ActionAfter, b);
        } else if (a)
            append_change(w, ActionRemoved, a);
        else if (b)
            append_change(w, ActionAdded, b);
    }
}
static void watch_name(const MemoryFile *f, unsigned action) {
    watch_change(f->directory ? WatchDir : WatchFile, action, &f->name, 0);
}
// Removal of the watch root wakes a signal-only subscriber even if the
// requested filter would ignore directory names. Its open handle keeps
// the actual directory object alive until the final close.
static void watch_retiring(const MemoryFile *f) {
    for (u32 mask = watched; mask; mask &= mask - 1) {
        DirectoryWatch *w = watches + __builtin_ctz(mask);
        if (w->signal_only && w->identity == f->identity)
            w->endpoint->completed = 1;
    }
}
static void advance_requests(void);
// Resolve an already waiting read at the boundary between distinct
// notifications. Buffered notifications may still share the next read.
static void watch_move(const MemoryFile *source, const Name *dest, const MemoryFile *replaced) {
    if (!watched || same_name(&source->name, dest))
        return;
    if (replaced) {
        watch_name(replaced, ActionRemoved);
        advance_requests();
    }
    u32 kind = source->directory ? WatchDir : WatchFile;
    Name from = parent_name(&source->name), to = parent_name(dest);
    if (same_disk_name(&from, &to))
        watch_change(kind, ActionBefore, &source->name, dest);
    else {
        watch_name(source, ActionRemoved);
        advance_requests();
        watch_change(kind, ActionAdded, dest, 0);
    }
}
static void watch_modified(const MemoryFile *f, u32 filters) {
    watch_change(filters, ActionModified, &f->name, 0);
}
static u32 watch_collect(FileCursor *end, Message *op) {
    DirectoryWatch *w = watch_for(end);
    if (!w)
        return 995;
    if (!w->used && !w->overflow)
        return PipeDeferred;
    int lost = w->overflow || w->used > op->n;
    op->n = lost ? 0 : w->used;
    if (op->n)
        memcpy(op->data, w->data, op->n);
    w->used = w->overflow = w->last = 0;
    return lost ? WatchRescan : 0;
}
