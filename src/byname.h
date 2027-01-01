// Lookup and use the target in one broker operation. No transient open
// consumes an application handle or races a rename by another process.
static u32 path_operation(unsigned owner, Message *m, unsigned n) {
    Name name = {0};
    int rename = m->op == RenameDisk;
    enum { ReplaceName = 1, PosixRename = 2, ReplaceReadOnly = 64 };
    if ((n && !disk_name(&name, m->data, n, 0)) || (!rename && m->a > 1))
        return 123;
    if (rename && (m->a & ~(ReplaceName | PosixRename | ReplaceReadOnly)))
        return 50;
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
        if (source->archive || source->directory)
            return 50;
        if (source->pending)
            return DeletePending;
        if (source->image_owners || mapped_file(source, 0))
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
        if (!parent_permits(&name, 0))
            return 5;
        if (target && target != source) {
            if (!(m->a & ReplaceName))
                return 183;
            if (target->archive || target->directory || !file_permits(target, FileDelete))
                return 5;
            if ((file_flags(target) & 1) &&
                (!(m->a & ReplaceReadOnly) || !file_permits(target, WriteMetadata)))
                return 5;
            if (disk_open(target)) {
                // A traditional replacement rejects the live destination
                // before looking at its share mode. Only the POSIX variant
                // can detach the old stream, and requires delete sharing.
                if (!(m->a & PosixRename))
                    return 5;
                if (disk_denies(target, 4))
                    return 32;
                unlink_open_stream(target);
                advance_requests();
                target = 0;
            }
        }
        move_entry(source, &name, target);
        return 0;
    }
    if (!target)
        return 2;
    if (!file_permits(target, m->op == PathDetails ? ReadMetadata : FileDelete))
        return 5;
    if (m->op == PathDetails) {
        file_snapshot(m, target, 1);
        return 0;
    }
    if (m->op != UnlinkDisk || target->directory)
        return 50;
    if (disk_denies(target, 4))
        return 32;
    if (target->archive || (file_flags(target) & 1))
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
// Return a coherent virtual volume snapshot. No host file-system queries.
static void volume_info(unsigned owner, Message *m) {
    unsigned n = m->n;
    u64 handle = m->value;
    m->value = m->n = 0;
    if (m->a > 1 || (m->a && n) || (!m->a && handle)) {
        m->error = 87;
        return;
    }
    if (m->a) {
        Handle *h = lookup(owner, handle);
        if (!h || !h->file) {
            m->error = 6;
            return;
        }
    } else if (n) {
        Name path = {0};
        if (!disk_name(&path, m->data, n, 0)) {
            m->error = 123;
            return;
        }
        MemoryFile *entry = find_disk(&path);
        if (!entry || !entry->directory || entry->pending) {
            m->error = !entry ? (disk_parent_exists(&path) ? 2 : 3) : entry->pending ? 5 : 267;
            return;
        }
    }
    m->n = 16;
    encode(m->data, 8, volume_serial);
    encode(m->data + 8, 8, volume_root_file.created);
    m->a = committed_except(0);
    m->b = volume_capacity;
    m->value = 1;
}
