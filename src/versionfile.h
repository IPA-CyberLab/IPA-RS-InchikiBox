// Traverse only the numeric path RT_VERSION / 1 / language. An unlinked
// file is data. Never borrow pointers into the read cache across a fetch.
typedef struct {
    LinkInput *input;
    u32 base, bytes, entries;
} VersionDirectory;
static int version_metadata(VersionDirectory *d, unsigned pos, u8 *dest, unsigned n) {
    return !(pos & 3) && pos <= d->bytes && n <= d->bytes - pos &&
           link_fetch(d->input, (u64)d->base + pos, dest, n);
}
static unsigned version_preference(unsigned id) {
    switch (id) {
    case 0:
        return 0;
    case 0x411:
        return 1;
    case 0x11:
        return 2;
    case 0x409:
        return 3;
    default:
        return 4;
    }
}
static u32 version_step(VersionDirectory *d, unsigned level, unsigned *at) {
    u8 table[16], row[8];
    if (!version_metadata(d, *at, table, sizeof table))
        return 13;
    unsigned names = decode(table + 12, 2), ids = decode(table + 14, 2);
    unsigned pos = *at + sizeof table;
    if (names + ids > (d->bytes - pos) / 8 || names + ids > ResourceNodes - d->entries)
        return 13;
    d->entries += names + ids;
    unsigned best = 5, target = 0, previous = 0;
    pos += 8 * names;
    for (unsigned i = 0; i < ids; i++, pos += 8) {
        if (!version_metadata(d, pos, row, sizeof row))
            return 13;
        u32 id = decode(row, 4), child = decode(row + 4, 4);
        if (id > 65535 || (i && previous >= id) || !!(child & ResourceFlag) != (level < 2))
            return 13;
        previous = id;
        if (level < 2 && id != (level ? 1u : 16u))
            continue;
        unsigned rank = level == 2 ? version_preference(id) : 0;
        if (rank < best) {
            best = rank;
            target = child & ~ResourceFlag;
        }
    }
    if (best == 5)
        return !level ? NoResourceType : level == 1 ? NoResourceName : NoResourceLanguage;
    // Every selected directory and the final data entry must occupy its
    // own range. The third level points to a leaf, never another table.
    if (target < pos || (target & 3))
        return 13;
    *at = target;
    return 0;
}
static u32 version_file_data(LinkInput *in, u32 length, u8 *out, unsigned cap, unsigned *size) {
    LinkImageHeader head;
    if (!link_header(in, length, &head))
        return NoResourceData;
    const u8 *entry = head.bytes + head.directories + 16;
    u32 base = decode(entry, 4), bytes = decode(entry + 4, 4);
    if (!base && !bytes)
        return NoResourceData;
    if (!base || !link_region(in, base, bytes, 0))
        return 13;
    VersionDirectory d = {.input = in, .base = base, .bytes = bytes};
    unsigned pos = 0;
    for (unsigned level = 0; level < 3; level++) {
        u32 err = version_step(&d, level, &pos);
        if (err)
            return err;
    }
    u8 data[16];
    if (!version_metadata(&d, pos, data, sizeof data))
        return 13;
    u32 rva = decode(data, 4), n = decode(data + 4, 4);
    if (rva < base || rva - base < pos + sizeof data || rva - base > bytes ||
        n > bytes - (rva - base) || !n || decode(data + 12, 4))
        return 13;
    if (n > cap)
        return 50;
    if (!link_fetch(in, rva, out, n))
        return 13;
    *size = n;
    return 0;
}
