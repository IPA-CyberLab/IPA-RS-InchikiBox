// One non-elevated guest token per session. The worker supplies neither
// group membership nor a grant. All ACEs are revalidated on load and IPC.
enum {
    FileAll = 0x1f01ff,
    FileRead = 0x120089,
    FileWrite = 0x120116,
    FileExecute = 0x1200a0,
    FileDelete = 0x10000,
    FileReadControl = 0x20000,
    FileWriteDac = 0x40000,
    FileDaclPresent = 4,
    FileDaclAutoInherited = 0x400,
    FileDaclProtected = 0x1000,
    FileSystemOwner = 0x4000 // private volume flag, never a descriptor control bit
};
// More names in a package volume share the existing total ACL budget.
// Charge pending files until last close and include any replacement once.
enum { VolumeAclBytes = FileCount * FileAclBytes };
static int acl_room(const MemoryFile *old, unsigned size) {
    if (size > FileAclBytes)
        return 0;
    for (unsigned i = 0; i < file_count; ++i)
        if (files + i != old)
            size += files[i].acl.size;
    return size <= VolumeAclBytes;
}
static u32 file_map_generic(u32 mask) {
    return (mask & 0x0fffffffu) | ((mask >> 31) ? FileRead : 0) |
           (mask & 0x40000000u ? FileWrite : 0) | (mask & 0x20000000u ? FileExecute : 0) |
           (mask & 0x10000000u ? FileAll : 0);
}
static u32 file_acl_check(const u8 *p, unsigned n) {
    if (!n)
        return 0; // Present NULL DACL, distinct from a header with zero ACEs.
    if (n > FileAclBytes)
        return 50;
    if (n < 8 || (p[0] != 2 && p[0] != 4) || p[1] || decode(p + 2, 2) != n || decode(p + 6, 2))
        return 1336;
    unsigned count = decode(p + 4, 2);
    n -= 8;
    p += 8;
    for (unsigned i = 0; i < count; i++) {
        if (n < 16)
            return 1336;
        unsigned size = decode(p + 2, 2);
        if (size > n || size < 16 || p[8] != 1 || p[9] > SidLimit || size != 16u + 4u * p[9])
            return 1336;
        if (p[0] > 1 || (p[1] & ~31u) || (decode(p + 4, 4) & ~(FileAll | 0xf0000000u)))
            return 50;
        // Creator placeholders and OWNER RIGHTS require additional semantics.
        if (decode(p + 10, 6) == (3ul << 40))
            return 50;
        n -= size;
        p += size;
    }
    return n ? 1336 : 0;
}
static int file_permits(const MemoryFile *f, u32 access) {
    const FileAcl *acl = &f->acl;
    // Implicit policy on creation is full control for the token owner.
    if (!acl->size)
        return 1;
    u32 pending = file_map_generic(access);
    if (!(acl->control & FileSystemOwner))
        pending &= ~(FileReadControl | FileWriteDac);
    GuestSid user;
    sid_known(39, 0, &user);
    const u8 *p = acl->data + 8;
    for (unsigned i = 0; pending && i < decode(acl->data + 4, 2); i++, p += decode(p + 2, 2)) {
        if (p[1] & 8) // INHERIT_ONLY_ACE never grants access to this file
            continue;
        GuestSid trustee;
        memcpy(trustee.data, p + 8, decode(p + 2, 2) - 8);
        if (!sid_equal(&trustee, &user) && !token_member(&trustee))
            continue;
        u32 bits = pending & file_map_generic(decode(p + 4, 4));
        if (p[0] && bits)
            return 0;
        pending &= ~bits;
    }
    return !pending;
}
// The descriptor is self-relative. No host address is stored in the reply.
static void file_descriptor(const MemoryFile *f, Message *m) {
    u8 *out = m->data;
    unsigned n = 20;
    encode(out, 4, 0x80000001u);
    memset(out + 4, 0, 16);
    GuestSid sid;
    for (unsigned i = 0; i < 2; i++)
        if (m->a & (1u << i)) {
            sid_known(i ? 28 : (f->acl.control & FileSystemOwner) ? 22 : 39, 0, &sid);
            encode(out + 4 + 4 * i, 4, n);
            memcpy(out + n, sid.data, sid_size(&sid));
            n += sid_size(&sid);
        }
    if (m->a & 4) {
        const FileAcl *acl = &f->acl;
        encode(out + 2, 2, 0x8000 | FileDaclPresent |
                              (acl->control & (FileDaclProtected | FileDaclAutoInherited)));
        if (!acl->control || acl->size) {
            encode(out + 16, 4, n);
            if (acl->control) {
                memcpy(out + n, acl->data, acl->size);
                n += acl->size;
            } else {
                sid_known(39, 0, &sid);
                unsigned size = sid_size(&sid);
                encode(out + n, 8, 2ul | ((16ul + size) << 16) | (1ul << 32));
                encode(out + n + 8, 4, (8 + size) << 16);
                encode(out + n + 12, 4, FileAll);
                memcpy(out + n + 16, sid.data, size);
                n += 16 + size;
            }
        }
    }
    m->n = n;
}
static u32 file_security_request(unsigned owner, Message *m) {
    unsigned n = m->n, path = m->b;
    u64 handle = m->value;
    m->n = 0;
    if (path > n || n > sizeof m->data || m->c > 1 || (!!handle == !!path))
        return 87;
    if (!m->c) {
        if (n != path || !m->a)
            return 87;
        if (m->a & ~7u)
            return 50;
    } else if ((m->a & ~0x80000000u) != 4)
        return 50;
    MemoryFile *file;
    u32 right = m->c ? FileWriteDac : FileReadControl;
    if (handle) {
        Handle *h = lookup(owner, handle);
        if (!h || !h->file)
            return 6;
        if (!(h->granted & right))
            return 5;
        file = h->file;
    } else {
        Name name = {0};
        if (!disk_name(&name, m->data, path, 0))
            return 123;
        if (!disk_parent_exists(&name))
            return 3;
        file = find_disk(&name);
        if (!file)
            return 2;
        if (file->pending || !file_permits(file, right))
            return 5;
    }
    if (m->c && (file->acl.control & FileSystemOwner))
        return 5;
    if ((file->directory || file->archive) && (m->c || !file->acl.control))
        return 50;
    if (!m->c) {
        file_descriptor(file, m);
        return 0;
    }
    unsigned size = n - path;
    u32 status = file_acl_check(m->data + path, size);
    if (status)
        return status;
    if (!acl_room(file, size))
        return 112;
    file->acl.control = FileDaclPresent |
                        (file->acl.control & (FileDaclProtected | FileDaclAutoInherited)) |
                        (m->a >> 31 ? FileDaclProtected : 0);
    file->acl.size = size;
    if (size)
        memcpy(file->acl.data, m->data + path, size);
    file->changed = disk_now;
    state_dirty = 1;
    watch_modified(file, WatchSecurity);
    return 0;
}
