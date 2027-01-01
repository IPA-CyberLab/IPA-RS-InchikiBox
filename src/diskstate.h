// This serial distinguishes virtual volumes. It is neither a credential nor
// a Linux device number. No new system call is allowed after confinement.
static void root_time(u64 value) {
    if (!value || value >> 63)
        fail("invalid volume creation time", value);
    volume_root_file.created = volume_root_file.accessed = volume_root_file.written =
        volume_root_file.changed = value;
}
static void initial_volume(void) {
    root_time(utc_filetime());
    enum { RandomBytes = Audit == 0xc000003e ? 318 : 278 };
    long n;
    do {
        n = call(RandomBytes, &volume_serial, 8, 0);
    } while (n == -4);
    if (n != 8)
        fail("volume serial unavailable", n);
    if (!(u32)volume_serial)
        volume_serial |= 1;
}
// Preserve the original file and registry records byte for byte. Follow
// them with stable identifiers in the same order as linked files.
enum { LegacyHeader = 24, IdentityHeader = 32, IdentityRow = 20 };
static const u8 id_marker[8] = {'I', 'B', 'F', 'I', 'L', 'E', 'S', 2};
static unsigned save_identities(u8 *p, unsigned pos) {
    if (pos > state_room() - IdentityHeader)
        fail("state identity header", pos);
    // A v3 trailer is only needed for nonresident streams small enough
    // that reconstruction from the current name and length would be wrong.
    _Static_assert(PackageEntries < 32, "allocation mask width");
    unsigned marker = pos, row = 0;
    u32 mask = 0, acl_mask = 0;
    memcpy(p + pos, id_marker, 8);
    encode(p + pos + 8, 8, volume_serial);
    encode(p + pos + 16, 8, last_file_index);
    encode(p + pos + 24, 8, volume_root_file.created);
    pos += IdentityHeader;
    for (unsigned i = 0; i < file_count; i++) {
        const MemoryFile *f = files + i;
        if (f->pending || delete_armed(f))
            continue;
        if (pos > state_room() - IdentityRow || !f->identity || f->identity > last_file_index)
            fail("state identity row", i);
        if (!f->directory && f->nonresident && f->length <= resident_limit(&f->name))
            mask |= 1u << row;
        if (f->acl.control)
            acl_mask |= 1u << row;
        row++;
        encode(p + pos, 8, f->identity);
        encode(p + pos + 8, 8, f->changed);
        encode(p + pos + 16, 4, file_flags(f));
        pos += IdentityRow;
    }
    if (mask || acl_mask) {
        if (pos > state_room() - 4)
            fail("state allocation history", pos);
        p[marker + 7] = 3;
        encode(p + pos, 4, mask);
        pos += 4;
    }
    // A v4 trailer includes the allocation word even when zero, followed
    // by an ACL bitmap. The row order omits delete-pending objects.
    if (acl_mask) {
        if (!acl_room(0, 0))
            fail("state file ACL budget", file_count);
        p[marker + 7] = 4;
        if (pos > state_room() - 4)
            fail("state protection mask", pos);
        encode(p + pos, 4, acl_mask);
        pos += 4;
        for (unsigned i = 0; i < file_count; i++) {
            const MemoryFile *f = files + i;
            if (f->pending || delete_armed(f) || !f->acl.control)
                continue;
            if ((f->acl.control & ~(FileDaclProtected | FileDaclAutoInherited | FileSystemOwner)) !=
                    FileDaclPresent ||
                (f->archive && !(f->acl.control & FileSystemOwner)) ||
                ((f->acl.control & FileSystemOwner) && !f->acl.size) ||
                f->acl.size > FileAclBytes || pos > state_room() - 4 - f->acl.size)
                fail("state file protection", i);
            encode(p + pos, 2, f->acl.control);
            encode(p + pos + 2, 2, f->acl.size);
            memcpy(p + pos + 4, f->acl.data, f->acl.size);
            pos += 4 + f->acl.size;
        }
    }
    return pos;
}
static void load_identities(const u8 *p, unsigned pos, unsigned used) {
    if (pos == used) {
        // Legacy states did not expose IDs. Number them once on migration
        // and persist even if this session only read existing file data.
        for (unsigned i = 0; i < file_count; i++) {
            files[i].identity = ++last_file_index;
            files[i].changed = files[i].written;
        }
        state_dirty = 1;
        return;
    }
    if (pos > used || used - pos < LegacyHeader || decode(p + pos, 7) != decode(id_marker, 7))
        fail("invalid state identity header", pos);
    unsigned version = p[pos + 7], header = version == 1 ? LegacyHeader : IdentityHeader;
    unsigned rows = header + file_count * IdentityRow;
    unsigned trailer = version == 3 ? 4 : version == 4 ? 8 : 0;
    if (version < 1 || version > 4 || used - pos < rows + trailer ||
        (version != 4 && used - pos != rows + trailer))
        fail("invalid state identity header", pos);
    u32 mask = trailer ? decode(p + pos + rows, 4) : 0;
    if ((mask >> file_count) || (version == 3 && !mask))
        fail("invalid allocation mask", mask);
    if (version == 4) {
        u32 acl_mask = decode(p + pos + rows + 4, 4);
        if (!acl_mask || (acl_mask >> file_count))
            fail("invalid file protection mask", acl_mask);
        unsigned start = pos + rows + 8, remaining = VolumeAclBytes;
        for (unsigned i = 0; i < file_count; i++) {
            if (!(acl_mask & (1u << i)))
                continue;
            MemoryFile *f = files + i;
            if (used - start < 4)
                fail("invalid file protection row", i);
            FileAcl *acl = &f->acl;
            acl->control = decode(p + start, 2);
            acl->size = decode(p + start + 2, 2);
            start += 4;
            if ((acl->control & ~(FileDaclProtected | FileDaclAutoInherited | FileSystemOwner)) !=
                    FileDaclPresent ||
                (f->archive && !(acl->control & FileSystemOwner)) ||
                ((acl->control & FileSystemOwner) && (!acl->size || !archive_capacity || !state_scope[0])) ||
                (f->directory && !acl->size) ||
                acl->size > remaining || acl->size > used - start || file_acl_check(p + start, acl->size))
                fail("invalid saved file DACL", i);
            remaining -= acl->size;
            memcpy(acl->data, p + start, acl->size);
            start += acl->size;
        }
        if (start != used)
            fail("invalid file protection trailer", start);
    }
    volume_serial = decode(p + pos + 8, 8);
    last_file_index = decode(p + pos + 16, 8);
    if (last_file_index == ~0ul)
        fail("reserved root identity", last_file_index);
    if (!(u32)volume_serial)
        fail("invalid state volume serial", volume_serial);
    if (version == 1)
        state_dirty = 1; // Use migration time when no creation time was recorded.
    else
        root_time(decode(p + pos + 24, 8));
    pos += header;
    for (unsigned i = 0; i < file_count; i++, pos += IdentityRow) {
        MemoryFile *f = files + i;
        if (mask & (1u << i)) {
            if (f->directory || f->length > resident_limit(&f->name))
                fail("invalid allocation record", i);
            f->nonresident = 1;
        }
        f->identity = decode(p + pos, 8);
        f->changed = decode(p + pos + 8, 8);
        f->attributes = decode(p + pos + 16, 4);
        if (!f->identity || f->identity > last_file_index || f->changed >> 63)
            fail("invalid state identity", i);
        for (unsigned j = 0; j < i; j++)
            if (files[j].identity == f->identity)
                fail("duplicate state identity", i);
        if (f->directory ? f->attributes != 16
                         : ((f->attributes & ~MutableAttributes) ||
                            normalized_attrs(f->attributes) != f->attributes))
            fail("invalid state file attributes", i);
    }
}
