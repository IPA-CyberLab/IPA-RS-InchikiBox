// Lookup and use the target in one broker operation. No transient open
// consumes an application handle or races a rename by another process.
static u32 path_operation(unsigned owner, Message *m, unsigned n) {
    Name name = {0};
    if ((n && !disk_name(&name, m->data, n, 0)) || m->a > 1)
        return 123;
    int rename = m->op == RenameDisk;
    u64 root = rename ? m->b : m->value;
    if (rename && (!n || m->c > 1 || (m->c && root)))
        return 87;
    u32 error = relative_file(owner, &name, root);
    if (error)
        return rename && root && error == 3 ? 267 : error;
    MemoryFile *source = 0;
    if (rename) {
        Handle *h = lookup(owner, m->value);
        if (!h || !h->file)
            return 6;
        if (!(h->rights & 4))
            return 5;
        source = h->file;
        if (source->directory)
            return 50;
        if (source->pending)
            return DeletePending;
        if (source->image_owner || mapped_file(source, 0))
            return 32;
        if (m->c) {
            // A simple NT name refers to a sibling of the open file.
            unsigned prefix = leaf_index(&source->name);
            if (leaf_index(&name))
                return 123;
            if (prefix + n / 2 >= NameUnits)
                return 206;
            memmove(name.ch + prefix, name.ch, n + 2);
            memcpy(name.ch, source->name.ch, prefix * 2);
        }
    }
    if (!disk_parent_exists(&name))
        return 3;
    MemoryFile *target = name.ch[0] ? find_disk(&name) : &volume_root_file;
    if (target && target->pending)
        return DeletePending;
    if (rename) {
        if (target && target != source) {
            if (!m->a)
                return 183;
            if (target->directory || (file_flags(target) & 1))
                return 5;
            if (disk_open(target))
                return 32;
        }
        move_entry(source, &name, target);
        return 0;
    }
    if (!target)
        return 2;
    if (m->op == PathDetails) {
        file_snapshot(m, target, 1);
        return 0;
    }
    if (m->op != UnlinkDisk || target->directory)
        return 50;
    if (disk_denies(target, 4))
        return 32;
    if (file_flags(target) & 1)
        return CannotDelete;
    unlink_entry(target);
    return 0;
}
static void path_request(unsigned owner, Message *m) {
    unsigned n = m->n;
    m->n = 0;
    u32 error = path_operation(owner, m, n);
    m->value = !error;
    if (error)
        m->error = error;
}
