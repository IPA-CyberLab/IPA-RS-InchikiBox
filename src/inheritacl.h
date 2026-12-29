// Propagate a validated folder DACL. An inherited generic ACE can
// become two ACEs on a subdirectory. Map effective rights here and keep
// the original generic mask in an inherit-only ACE for the next level.
static int append_inherited(FileAcl *acl, const u8 *p, unsigned flags, u32 mask) {
    unsigned n = decode(p + 2, 2);
    if (n > FileAclBytes - acl->size)
        return 0;
    u8 *entry = acl->data + acl->size;
    memcpy(entry, p, n);
    entry[1] = flags | 16;
    encode(entry + 4, 4, mask);
    acl->size += n;
    return 1;
}
static u32 inherit_acl(FileAcl *out, const Name *name, int directory, int system) {
    if (out->control)
        return 0; // Explicit descriptors accepted here are protected.
    Name above = parent_name(name);
    MemoryFile *parent = find_disk(&above);
    if (!parent || !parent->acl.size)
        return 0;
    FileAcl draft = {.size = 8};
    unsigned entries = 0;
    const u8 *acl = parent->acl.data, *p = acl + 8;
    for (unsigned i = 0; i < decode(acl + 4, 2); ++i, p += decode(p + 2, 2)) {
        unsigned flags = p[1];
        u32 mask = decode(p + 4, 4), effective = file_map_generic(mask);
        int apply = flags & (directory ? 2 : 1);
        unsigned next = directory && !(flags & 4) ? flags & 3 : 0;
        if (apply) {
            unsigned combine = effective == mask ? next : 0;
            if (!append_inherited(&draft, p, combine, effective))
                return 50;
            ++entries;
            if (combine)
                next = 0;
        }
        if (next) {
            if (!append_inherited(&draft, p, next | 8, mask))
                return 50;
            ++entries;
        }
    }
    if (!entries)
        return system ? 50 : 0;
    draft.control = FileDaclPresent | (parent->acl.control & FileDaclAutoInherited) |
                    (system ? FileSystemOwner : 0);
    encode(draft.data, 8, 2ul | ((u64)draft.size << 16) | ((u64)entries << 32));
    if (file_acl_check(draft.data, draft.size))
        return 1336;
    *out = draft;
    return 0;
}
static int parent_permits(const Name *name, int directory) {
    Name parent = parent_name(name);
    MemoryFile *folder = find_disk(&parent);
    return !folder || file_permits(folder, directory ? 4 : 2);
}
