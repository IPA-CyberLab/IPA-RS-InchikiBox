// Flat session volume. The broker only manipulates these objects. Names
// arriving over IPC never become Linux pathnames.
static MemoryFile *find_disk(const Name *name) {
    for (unsigned i = 0; i < file_count; i++)
        if (same_name(&files[i].name, name))
            return files + i;
    return 0;
}
static int disk_denies(MemoryFile *file, unsigned right) {
    for (unsigned p = 0; p < Clients; p++)
        for (unsigned j = 0; j < opens[p]; j++) {
            Handle *h = &handles[p][j];
            if (h->file == file && (!right || (right & ~h->share)))
                return 1;
        }
    return 0;
}
static int disk_open(MemoryFile *file) {
    return disk_denies(file, 0);
}
static void remove_disk(MemoryFile *file) {
    MemoryFile *last = files + (--file_count);
    if (file != last) {
        *file = *last;
        for (unsigned p = 0; p < Clients; p++)
            for (unsigned j = 0; j < opens[p]; j++) {
                Handle *h = &handles[p][j];
                if (h->file == last)
                    h->file = file;
            }
    }
    memset(last, 0, sizeof *last);
    state_dirty = 1;
}
static u32 disk_path_operation(Message *m) {
    Name from = {0}, to = {0};
    int pair = m->op == MoveDisk || m->op == CopyDisk;
    unsigned n = pair ? m->a : m->n;
    if (n > m->n || m->n > sizeof m->data || !parse_units(&from, m->data, n, 1) ||
        (pair && !parse_units(&to, m->data + n, m->n - n, 1)))
        return 123;
    if (m->b > 1)
        return 87;
    MemoryFile *f = find_disk(&from);
    if (!f)
        return 2;
    if (f->pending)
        return 5;
    if (m->op == AttributesDisk) {
        // This volume currently stores ordinary archive files only.
        m->value = 0x20;
        return 0;
    }
    int copy = m->op == CopyDisk;
    if (disk_denies(f, copy ? 1 : 4))
        return 32;
    if (m->op == DeleteDisk) {
        if (disk_open(f))
            f->pending = state_dirty = 1;
        else
            remove_disk(f);
        return 0;
    }
    MemoryFile *target = find_disk(&to);
    if (target) {
        if (target->pending)
            return 5;
        if (copy && m->b)
            return 80;
        if (!copy && !m->b)
            return 183;
        if (target == f || disk_open(target))
            return 32;
    }
    if (copy) {
        if (!target) {
            if (file_count >= FileCount)
                return 112;
            target = files + file_count++;
        }
        *target = *f;
        target->name = to;
    } else {
        f->name = to;
        // Compaction may move the source. No retained pointer is used below.
        if (target)
            remove_disk(target);
    }
    state_dirty = 1;
    return 0;
}
static void disk_names(Message *m) {
    m->value = 1;
    unsigned status = disk_path_operation(m);
    m->n = 0;
    if (status) {
        m->value = m->op == AttributesDisk ? 0xffffffffu : 0;
        m->error = status;
    }
}
static u32 disk_seek(Handle *h, Message *m) {
    if (!h || !h->file)
        return 6;
    MemoryFile *f = h->file;
    if (m->n)
        return 87;
    u64 result;
    if (m->op == SizeDisk)
        result = f->length;
    else if (m->op == TypeDisk)
        result = 1;
    else if (m->op == SeekDisk) {
        if (!(h->rights & 3))
            return 5;
        if (m->c > 2)
            return 87;
        u64 base = m->c == 2 ? f->length : m->c == 1 ? h->cursor : 0;
        u64 shift = ((u64)m->b << 32) | m->a;
        if (m->c && (shift >> 63) && 0ul - shift > base)
            return 131;
        result = base + shift;
        if (result >> 63)
            return 87;
        h->cursor = result;
    } else {
        if (!(h->rights & 2))
            return 5;
        if (h->cursor > FileBytes)
            return 112;
        result = h->cursor;
        if (result > f->length)
            memset(f->bytes + f->length, 0, result - f->length);
        f->length = result;
        state_dirty = 1;
    }
    m->a = result;
    m->b = result >> 32;
    return 0;
}
static void disk_position(Handle *h, Message *m) {
    u32 status = disk_seek(h, m);
    m->n = 0;
    m->value = !status;
    if (status)
        m->error = status;
}
