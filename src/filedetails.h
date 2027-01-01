// Broker-side metadata for open disk files. It never exports a Linux file
// id, descriptor, path or time structure to either PE.
enum { MutableAttributes = 1 | 2 | 4 | 32 | 128 }; // read-only, hidden, system, archive, normal
static unsigned normalized_attrs(unsigned attrs) {
    return (attrs & ~128u) ? (attrs & ~128u) : 128;
}
static u32 change_attrs(MemoryFile *f, unsigned value) {
    if (value & ~MutableAttributes)
        return 50;
    if (f->directory)
        return 50;
    unsigned before = file_flags(f);
    f->attributes = normalized_attrs(value);
    f->changed = disk_now;
    if (before != file_flags(f))
        watch_modified(f, WatchAttrs);
    state_dirty = 1;
    return 0;
}
static void file_snapshot(Message *m, const MemoryFile *f, int details) {
    if (details) {
        disk_times(m->data, f);
        encode(m->data + 24, 8, f->changed);
        encode(m->data + 32, 4, file_flags(f));
    } else
        memset(m->data, 0, 36);
    encode(m->data + 36, 4, (!!f->pending) | (f->directory << 8));
    encode(m->data + 40, 8, f->identity);
    encode(m->data + 48, 8, volume_serial);
    encode(m->data + 56, 8, f->length);
    encode(m->data + 64, 8, stream_allocation(f, &f->name));
    unsigned len = units(&f->name);
    encode(m->data + DetailsName, 2, '\\');
    for (unsigned i = 0; i < len; i++)
        encode(m->data + DetailsName + 2 + 2 * i, 2, f->name.ch[i]);
    m->n = DetailsName + 2 + 2 * len;
}
static u32 details_operation(unsigned owner, Message *m, unsigned n) {
    if (m->op == SetDiskAttributes) {
        Name path = {0};
        if (!disk_name(&path, m->data, n, 0))
            return 123;
        if (!disk_parent_exists(&path))
            return 3;
        MemoryFile *f = find_disk(&path);
        if (!f)
            return 2;
        if (f->archive || f->pending || !file_permits(f, WriteMetadata))
            return 5;
        return change_attrs(f, m->a);
    }
    Handle *h = lookup(owner, m->value);
    if (!h || !h->file)
        return 6;
    MemoryFile *f = h->file;
    if (m->op == FileDetails) {
        if (n || m->a > 1)
            return 87;
        if (m->a && !(h->granted & ReadMetadata))
            return 5;
        // Group times and attributes in the same order as FILE_BASIC_INFO.
        m->b = h->granted;
        m->c = h->cursor->overlapped ? 0 : 32;
        file_snapshot(m, f, m->a);
        // Internal content stamp for a read-authorized worker. The
        // Win32/NT encoders never expose this word to the application.
        m->a = h->rights & 1 ? f->revision : 0;
        return 0;
    }
    if (f->archive)
        return 5;
    if (m->op == MarkDeletion) {
        enum { RequestDelete = 1, Posix = 2, CheckImage = 4, OnClose = 8, IgnoreReadOnly = 16 };
        if (n || m->b > 1 || m->c || (!m->b && m->a > 1))
            return 87;
        if (m->a & ~(RequestDelete | Posix | CheckImage | OnClose | IgnoreReadOnly))
            return 50;
        if (!h->cursor)
            return 6;
        if (!(h->rights & 4))
            return 5;
        // ON_CLOSE changes the shared file object, not every open of
        // the same name. Clearing without DELETE also works when idle.
        if (m->a & OnClose) {
            if (f->directory || f->pending)
                return 5;
            if (!(m->a & RequestDelete)) {
                if (h->cursor->delete_on_close) {
                    h->cursor->delete_on_close = 0;
                    deleting_cursors--;
                    state_dirty = 1;
                }
                return 0;
            }
            if (!h->cursor->delete_on_close)
                return 50;
            if ((file_flags(f) & 1) && (!(m->a & IgnoreReadOnly) || !(h->granted & WriteMetadata)))
                return CannotDelete;
            if (f->image_owners || mapped_file(f, 0))
                return CannotDelete;
            h->cursor->delete_on_close = m->a & Posix ? UnlinkOnClose : RetireOnClose;
            return 0;
        }
        // A basic disposition cannot cancel FILE_DELETE_ON_CLOSE.
        if (h->cursor->delete_on_close)
            return m->b ? 50 : 0;
        if (f->directory || (f->pending && f->pending != DeleteByHandle))
            return 5;
        int remove = !!(m->a & RequestDelete);
        if (remove && (file_flags(f) & 1) &&
            (!(m->a & IgnoreReadOnly) || !(h->granted & WriteMetadata)))
            return m->b ? CannotDelete : 5;
        if (f->image_owners || mapped_file(f, 0))
            return m->b ? CannotDelete : 32;
        // A pending disposition can be cancelled on a DELETE-capable
        // handle. A separate DeleteFileW has already consumed its request.
        f->pending = remove ? DeleteByHandle : 0;
        f->unlink_cursor = remove && (m->a & Posix) ? 1 + (h->cursor - positions) : 0;
        f->changed = disk_now;
        state_dirty = 1;
        return 0;
    }
    if (m->op != ChangeDetails || n != 40)
        return 87;
    if (f == &volume_root_file || !(h->granted & WriteMetadata))
        return 5;
    u64 time[4];
    for (unsigned i = 0; i < 4; i++) {
        time[i] = decode(m->data + 8 * i, 8);
        if (time[i] == ~0ul || time[i] == ~1ul)
            return 50; // No per-handle suppression yet.
        if (time[i] >> 63)
            return 87;
    }
    unsigned flags = decode(m->data + 32, 4);
    if (flags) {
        u32 status = change_attrs(f, flags);
        if (status)
            return status;
    }
    u32 changed = (time[0] && time[0] != f->created ? WatchCreated : 0) |
                  (time[1] && time[1] != f->accessed ? WatchAccess : 0) |
                  (time[2] && time[2] != f->written ? WatchWrite : 0);
    watch_modified(f, changed);
    if (time[0])
        f->created = time[0];
    if (time[1])
        f->accessed = time[1];
    if (time[2])
        f->written = time[2];
    f->changed = time[3] ? time[3] : disk_now;
    state_dirty = 1;
    return 0;
}
static void file_details(unsigned owner, Message *m) {
    unsigned n = m->n;
    m->n = 0;
    u32 status = details_operation(owner, m, n);
    m->value = !status;
    if (status)
        m->error = status;
}
