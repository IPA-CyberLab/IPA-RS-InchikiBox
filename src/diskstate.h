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
    if (pos > SlotBytes - IdentityHeader)
        fail("state identity header", pos);
    // A v3 trailer is only needed for nonresident streams small enough
    // that reconstruction from the current name and length would be wrong.
    _Static_assert(FileCount < 32, "allocation mask width");
    unsigned marker = pos, row = 0;
    u32 mask = 0;
    memcpy(p + pos, id_marker, 8);
    encode(p + pos + 8, 8, volume_serial);
    encode(p + pos + 16, 8, last_file_index);
    encode(p + pos + 24, 8, volume_root_file.created);
    pos += IdentityHeader;
    for (unsigned i = 0; i < file_count; i++) {
        const MemoryFile *f = files + i;
        if (f->pending)
            continue;
        if (pos > SlotBytes - IdentityRow || !f->identity || f->identity > last_file_index)
            fail("state identity row", i);
        if (!f->directory && f->nonresident && f->length <= resident_limit(&f->name))
            mask |= 1u << row;
        row++;
        encode(p + pos, 8, f->identity);
        encode(p + pos + 8, 8, f->changed);
        encode(p + pos + 16, 4, file_flags(f));
        pos += IdentityRow;
    }
    if (mask) {
        if (pos > SlotBytes - 4)
            fail("state allocation history", pos);
        p[marker + 7] = 3;
        encode(p + pos, 4, mask);
        pos += 4;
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
    unsigned trailer = version == 3 ? 4 : 0;
    if (version < 1 || version > 3 || used - pos != header + file_count * IdentityRow + trailer)
        fail("invalid state identity header", pos);
    u32 mask = trailer ? decode(p + used - 4, 4) : 0;
    if (trailer && (!mask || (mask >> file_count)))
        fail("invalid allocation mask", mask);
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
