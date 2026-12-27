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
    WatchExtended = 0x1000,
    WatchFull = 0x2000,
    WatchFormat = WatchExtended | WatchFull,
    WatchShift = 8,
    WatchBlocking = 128, // low byte of submission flags, below WatchShift
    WatchRescan = 1022,
    WatchClosed = 0x11001,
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
    u32 signal_only, additional, retiring;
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
    if (h->file->pending)
        return 5;
    if (!(h->granted & 1))
        return 5;
    if (!(flags & ~WatchSubtree) || (flags & WatchFormat) == WatchFormat)
        return 87;
    if (flags & ~(WatchMask | WatchSubtree | WatchFormat))
        return 50;
    if (!(flags & WatchMask) || (signal_only && (flags & WatchFormat)))
        return 87;
    if (capacity > FileBytes)
        return 50;
    DirectoryWatch *w = watch_for(h->cursor);
    if (w)
        // Format, selection and subtree choice all follow the first
        // successful registration. A fresh open can choose new settings.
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
    w->additional = w->retiring = 0;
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
    if (w->retiring) {
        h->cursor->completed = 0;
        return 5;
    }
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
static MemoryFile *find_disk(const Name *name);
static unsigned file_flags(const MemoryFile *file);
// Encode the snapshot at the instant of the mutation. Neither the object
// nor its parent has to be present by the time a queued read is delivered.
static void change_details(u8 *p, const MemoryFile *f, const Name *path) {
    Name directory = parent_name(path);
    MemoryFile *parent = directory.ch[0] ? find_disk(&directory) : &volume_root_file;
    u64 allocation = stream_allocation(f->length, path);
    encode(p + 8, 8, f->created);
    encode(p + 16, 8, f->written);
    encode(p + 24, 8, f->changed);
    encode(p + 32, 8, f->accessed);
    encode(p + 40, 8, allocation);
    encode(p + 48, 8, f->length);
    encode(p + 56, 4, file_flags(f));
    encode(p + 60, 4, 0); // no extended attributes or reparse tags
    encode(p + 64, 8, f->identity);
    encode(p + 72, 8, parent ? parent->identity : 0);
}
// A short ASCII leaf can be represented by a single NTFS + DOS name.
// The private volume never synthesizes an alternate name. The high bit
// on move records is observed on the reference OS, not an alias bit.
static unsigned notify_name_flags(const Name *path, int moved) {
    if (moved)
        return 0x80;
    const u16 *s = path->ch + leaf_index(path);
    unsigned count = 0, dot = 0;
    for (; *s; s++) {
        u16 c = *s;
        if (c == '.') {
            if (dot || !count)
                return 1;
            dot = 1;
            count = 0;
            continue;
        }
        if (++count > (dot ? 3u : 8u) || c <= 32 || c >= 127 || c == '+' || c == ',' || c == ';' ||
            c == '=' || c == '[' || c == ']')
            return 1;
    }
    return count ? 3 : 1;
}
static void append_change(DirectoryWatch *w, u32 action, const u16 *text, const MemoryFile *file,
                          const Name *path, int moved) {
    unsigned length = 0;
    while (text[length])
        length++;
    unsigned begin = (w->used + 3u) & ~3u;
    unsigned header = w->flags & WatchFormat ? 84 : 12;
    unsigned end = begin + header + length * 2;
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
    if (w->flags & WatchFormat)
        change_details(p, file, path);
    // FULL has a USHORT length followed by name flags and a reserved
    // byte. No DOS aliases are generated on the private volume.
    encode(p + header - 4, 4, length * 2);
    if (w->flags & WatchFull)
        p[82] = notify_name_flags(path, moved);
    for (unsigned k = 0; k < length; k++)
        encode(p + header + k * 2, 2, text[k]);
    w->last = begin;
    w->used = end;
}
static void watch_change(u32 filters, u32 action, const MemoryFile *file, const Name *old,
                         const Name *next, int moved) {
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
                append_change(w, action, a, file, old, moved);
        } else if (a && b) {
            append_change(w, ActionBefore, a, file, old, moved);
            append_change(w, ActionAfter, b, file, next, moved);
        } else if (a)
            append_change(w, ActionRemoved, a, file, old, moved);
        else if (b)
            append_change(w, ActionAdded, b, file, next, moved);
    }
}
static void watch_name(const MemoryFile *f, unsigned action) {
    watch_change(f->directory ? WatchDir : WatchFile, action, f, &f->name, 0, 0);
}
// Removal of the watch root wakes a signal-only subscriber even if the
// requested filter would ignore directory names. Its open handle keeps
// the actual directory object alive until the final close.
static void watch_retiring(const MemoryFile *f) {
    for (u32 mask = watched; mask; mask &= mask - 1) {
        DirectoryWatch *w = watches + __builtin_ctz(mask);
        if (w->identity == f->identity) {
            w->retiring = 1;
            if (w->signal_only)
                w->endpoint->completed = 1;
        }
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
        watch_change(kind, ActionBefore, source, &source->name, dest, 1);
    else {
        watch_change(kind, ActionRemoved, source, &source->name, 0, 1);
        advance_requests();
        watch_change(kind, ActionAdded, source, dest, 0, 1);
    }
}
static void watch_modified(const MemoryFile *f, u32 filters) {
    watch_change(filters, ActionModified, f, &f->name, 0, 0);
}
static u32 watch_collect(FileCursor *end, Message *op) {
    DirectoryWatch *w = watch_for(end);
    if (!w)
        return 995;
    if (w->retiring)
        return DeletePending;
    if (!w->used && !w->overflow)
        return PipeDeferred;
    int lost = w->overflow || w->used > op->n;
    op->n = lost ? 0 : w->used;
    if (op->n)
        memcpy(op->data, w->data, op->n);
    w->used = w->overflow = w->last = 0;
    return lost ? WatchRescan : 0;
}
