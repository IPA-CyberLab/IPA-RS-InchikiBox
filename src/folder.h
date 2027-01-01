// A bounded snapshot avoids holding any host directory or returning pointers
// to broker objects. The worker later converts it to WIN32_FIND_DATAA or W.
enum { DiskStatBytes = 36, DirectoryRow = DiskStatBytes + 2 };
_Static_assert((PackageEntries + 2) * (DirectoryRow + 2 * (NameUnits - 1)) <= FileBytes,
               "directory reply");
static void disk_times(u8 *out, const MemoryFile *f) {
    encode(out, 8, f ? f->created : 0);
    encode(out + 8, 8, f ? f->accessed : 0);
    encode(out + 16, 8, f ? f->written : 0);
}
static unsigned file_flags(const MemoryFile *file) {
    if (!file)
        return 16;
    return file->attributes ? file->attributes : file->directory ? 16 : 32;
}
static void disk_attributes(u8 *out, const MemoryFile *f) {
    encode(out, 4, file_flags(f));
    disk_times(out + 4, f);
    encode(out + 28, 4, 0);
    encode(out + 32, 4, f ? f->length : 0);
}
static u32 handle_times(unsigned owner, Message *m) {
    Handle *h = lookup(owner, m->value);
    if (!h || !h->file)
        return 6;
    MemoryFile *f = h->file;
    if (m->op == ReadTimes) {
        if (!(h->granted & ReadMetadata))
            return 5;
        if (m->n != 24)
            return 87;
        disk_times(m->data, f);
        return 0;
    }
    if (f->archive || f == &volume_root_file || !(h->granted & WriteMetadata))
        return 5;
    if (m->n != 24)
        return 87;
    u64 values[3];
    for (unsigned i = 0; i < 3; i++) {
        values[i] = decode(m->data + 8 * i, 8);
        if (values[i] == ~0ul)
            return 50; // suppress automatic updates on this handle
        if (values[i] >> 63)
            return 87;
    }
    u32 changed = (values[0] && values[0] != f->created ? WatchCreated : 0) |
                  (values[1] && values[1] != f->accessed ? WatchAccess : 0) |
                  (values[2] && values[2] != f->written ? WatchWrite : 0);
    watch_modified(f, changed);
    if (values[0])
        f->created = values[0];
    if (values[1])
        f->accessed = values[1];
    if (values[2])
        f->written = values[2];
    f->changed = disk_now;
    state_dirty = 1;
    m->n = 0;
    return 0;
}
static int disk_match(const u16 *pattern, const u16 *text) {
    if (pattern[0] == '*' && pattern[1] == '.' && pattern[2] == '*' && !pattern[3])
        return 1;
    const u16 *after = 0, *retry = 0;
    while (*text) {
        if (*pattern == '*') {
            after = ++pattern;
            retry = text;
        } else if (*pattern == '?' || disk_fold(*pattern) == disk_fold(*text)) {
            pattern++;
            text++;
        } else if (after) {
            pattern = after;
            text = ++retry;
        } else
            return 0;
    }
    while (*pattern == '*')
        pattern++;
    return !*pattern;
}
static void match_entry(Message *m, const u16 *mask, const u16 *name, const MemoryFile *file) {
    if (!disk_match(mask, name))
        return;
    unsigned n = 0;
    while (name[n])
        n++;
    u8 *r = m->data + m->n;
    disk_attributes(r, file);
    encode(r + DiskStatBytes, 2, n * 2);
    for (unsigned i = 0; i < n; i++)
        encode(r + DirectoryRow + 2 * i, 2, name[i]);
    m->n += DirectoryRow + 2 * n;
}
static u32 scan_directory(Message *m, const Name *pattern) {
    Name dir = parent_name(pattern);
    if (!disk_directory(&dir))
        return 3;
    MemoryFile *folder = find_disk(&dir);
    if (folder && !file_permits(folder, 1))
        return 5;
    const u16 *match = pattern->ch + leaf_index(pattern);
    m->n = 0;
    match_entry(m, match, u".", find_disk(&dir));
    Name parent = parent_name(&dir);
    match_entry(m, match, u"..", find_disk(&parent));
    for (unsigned i = 0; i < file_count; i++) {
        MemoryFile *file = files + i;
        Name prefix = parent_name(&file->name);
        if (!file->pending && same_disk_name(&dir, &prefix))
            match_entry(m, match, file->name.ch + leaf_index(&file->name), file);
    }
    return m->n ? 0 : 2;
}
static u32 change_directory(unsigned owner, Message *m) {
    Name path = {0};
    if (m->n && !disk_name(&path, m->data, m->n, m->op == ScanFolder))
        return 123;
    if (m->op == ScanFolder)
        return m->n ? scan_directory(m, &path) : 2;
    m->n = 0;
    MemoryFile *file = find_disk(&path);
    if (!disk_parent_exists(&path))
        return 3;
    switch (m->op) {
    case ChangeFolder:
        if (!disk_directory(&path))
            return file ? 267 : 2;
        if (file && !file_permits(file, 32))
            return 5;
        working[owner] = path;
        return 0;
    case ReadAttributes:
        if (!file && path.ch[0])
            return 2;
        if (file && (file->pending || !file_permits(file, ReadMetadata)))
            return 5;
        disk_attributes(m->data, file);
        m->n = DiskStatBytes;
        return 0;
    case CreateFolder:
        if (!path.ch[0] || file)
            return 183;
        if (file_count >= entry_limit() || last_file_index >= ~1ul)
            return 112;
        if (!parent_permits(&path, 1))
            return 5;
        FileAcl inherited = {0};
        u32 error = inherit_acl(&inherited, &path, 1, 0);
        if (error)
            return error;
        if (!acl_room(0, inherited.size))
            return 112;
        file = files + file_count++;
        *file = (MemoryFile){.name = path,
                             .acl = inherited,
                             .directory = 1,
                             .changed = disk_now,
                             .identity = ++last_file_index,
                             .created = disk_now,
                             .accessed = disk_now,
                             .written = disk_now};
        watch_name(file, ActionAdded);
        state_dirty = 1;
        return 0;
    case RemoveFolder:
        if (!path.ch[0])
            return 5;
        if (!file)
            return 2;
        if (!file->directory)
            return 267;
        if (file->pending || !file_permits(file, FileDelete))
            return 5;
        for (unsigned i = 0; i < Clients; i++)
            if (same_disk_name(&working[i], &path))
                return 32;
        for (unsigned i = 0; i < file_count; i++) {
            if (files[i].pending == DetachedStream)
                continue;
            Name parent = parent_name(&files[i].name);
            if (same_disk_name(&parent, &path))
                return 145;
        }
        if (disk_denies(file, 4))
            return 32;
        if (disk_open(file)) {
            file->pending = state_dirty = 1;
            watch_retiring(file);
        } else
            remove_disk(file);
        return 0;
    default:
        return 87;
    }
}
static void folder_request(unsigned owner, Message *m) {
    u32 status = (m->op == ReadTimes || m->op == SetTimes) ? handle_times(owner, m)
                                                           : change_directory(owner, m);
    if (status) {
        m->error = status;
        m->n = 0;
    }
    m->value = !status;
}
