// Three counted names, one private volume. Validate the entire operation
// before notifying any observer. A failed preflight leaves all names intact.
static int replaceable_file(const MemoryFile *f) {
    return !f->pending && !f->directory && !f->archive && !(f->acl.control & FileSystemOwner);
}
static u32 replace_disk(const Message *m) {
    if (m->c & ~6u)
        return 50;
    unsigned n = m->n, a = m->a, b = m->b;
    Name target = {0}, source = {0}, backup = {0};
    if (n > sizeof m->data || a > n || b > n - a || !disk_name(&target, m->data, a, 0) ||
        !disk_name(&source, m->data + a, b, 0))
        return 123;
    unsigned keep = n - a - b;
    if (keep && !disk_name(&backup, m->data + a + b, keep, 0))
        return 123;
    if (!disk_parent_exists(&target) || !disk_parent_exists(&source) ||
        (keep && !disk_parent_exists(&backup)))
        return 3;
    MemoryFile *old = find_disk(&target), *fresh = find_disk(&source);
    if (!old || !fresh)
        return 2;
    if (!replaceable_file(old) || !replaceable_file(fresh) || (file_flags(old) & 1) ||
        !file_permits(old, FileRead | FileWrite | FileDelete) ||
        !file_permits(fresh, FileRead | FileDelete) || !parent_permits(&target, 0))
        return 5;
    if (old == fresh || disk_denies(old, 1 | 4) || disk_open(fresh))
        return 32;
    int detach = !keep && open_file_handles(old);
    MemoryFile *prior = keep ? find_disk(&backup) : 0;
    if (keep && !parent_permits(&backup, 0))
        return 5;
    if (prior) {
        if (prior == old || prior == fresh)
            return 87;
        if (!replaceable_file(prior) || (file_flags(prior) & 1) || !file_permits(prior, FileDelete))
            return 5;
        if (disk_open(prior))
            return 32;
    }
    int merge = file_permits(fresh, FileWriteDac);
    if (!merge && !m->c)
        return 5;
    if (merge && (keep || detach) && !acl_room(fresh, old->acl.size))
        return 112;
    // Keep the new stream's ID, contents and write time. A retained backup
    // still owns the old file ID, including handles opened with delete sharing.
    fresh->created = old->created;
    if (merge)
        fresh->acl = old->acl;
    if (keep) {
        move_entry(old, &backup, prior);
        // Replacing an existing backup can compact the object table.
        if (prior)
            fresh = find_disk(&source);
        advance_requests();
    } else if (detach) {
        // Retain the original bytes, ID and quota charge until last close.
        // Subsequent opens resolve the new stream, even from the same client.
        watch_name(old, ActionRemoved);
        old->pending = DetachedStream;
        advance_requests();
    }
    move_entry(fresh, &target, keep || detach ? 0 : old);
    return 0;
}
