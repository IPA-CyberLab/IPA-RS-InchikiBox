// Renaming a directory is one broker transaction. Validate all affected
// paths first, including non-open descendants. An open child, mapping,
// or working directory must not be silently detached from its namespace.
static int at_or_below(const Name *path, const Name *dir) {
    unsigned len = units(dir);
    return units(path) >= len && disk_prefix(path, dir, len) &&
           (!path->ch[len] || path->ch[len] == '\\');
}
static u32 move_folder(MemoryFile *source, const Name *dest) {
    const Name old = source->name;
    if (!old.ch[0] || !dest->ch[0])
        return 5;
    if (at_or_below(dest, &old) && !same_disk_name(&old, dest))
        return 5;
    MemoryFile *present = find_disk(dest);
    if (present && present != source)
        return 183;
    for (unsigned i = 0; i < Clients; i++)
        if (at_or_below(working + i, &old))
            return 32;
    unsigned prefix = units(&old), changed = units(dest);
    for (unsigned i = 0; i < file_count; i++) {
        MemoryFile *f = files + i;
        if (f->pending == DetachedStream || !at_or_below(&f->name, &old))
            continue;
        if (f->archive || f->pending || f->image_owners || mapped_file(f, 0) || disk_denies(f, 4))
            return 32;
        if (units(&f->name) - prefix + changed >= NameUnits)
            return 206;
    }
    if (same_name(&old, dest))
        return 0;
    watch_move(source, dest, present);
    for (unsigned i = 0; i < file_count; i++) {
        Name *path = &files[i].name;
        if (files[i].pending == DetachedStream || !at_or_below(path, &old))
            continue;
        unsigned suffix = units(path) - prefix;
        memmove(path->ch + changed, path->ch + prefix, (suffix + 1) * 2);
        memcpy(path->ch, dest->ch, changed * 2);
    }
    source->changed = disk_now;
    state_dirty = 1;
    return 0;
}
