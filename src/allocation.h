// Count leaf characters for a newly created unnamed stream on the reference
// NTFS volume. Short ASCII names share a single NTFS + DOS name record.
static int short_ascii_leaf(const u16 *s) {
    unsigned count = 0, dot = 0;
    for (; *s; s++) {
        u16 c = *s;
        if (c == '.') {
            if (dot || !count)
                return 0;
            dot = 1;
            count = 0;
            continue;
        }
        if (++count > (dot ? 3u : 8u) || c <= 32 || c >= 127 || c == '+' || c == ',' || c == ';' ||
            c == '=' || c == '[' || c == ']')
            return 0;
    }
    return count != 0;
}
// Estimate only the space occupied by the first 8.3 alias in the record.
// The private filesystem does not expose aliases or resolve collisions.
// Only ASCII contributes to the stem and extension on the en-US reference
// systems. Long names with a short surviving stem also use a checksum.
static unsigned alias_units(const u16 *s) {
    const u16 *last = 0;
    const u16 *first = s;
    while (*first == '.')
        first++;
    for (unsigned i = first - s; s[i]; i++)
        if (s[i] == '.')
            last = s + i;
    unsigned stem = 0, extension = 0;
    for (; *s; s++) {
        if (*s <= 32 || *s >= 127 || *s == '.')
            continue;
        if (last && s > last) {
            if (extension < 3)
                extension++;
        } else if (stem < 6)
            stem++;
    }
    return stem + (stem < 3 ? 4 : 0) + 2 + (extension ? extension + 1 : 0);
}
static unsigned resident_limit(const Name *path) {
    unsigned start = leaf_index(path), characters = units(path) - start;
    unsigned resident = 744 - (characters / 4) * 8;
    if (!long_names_only && characters && !short_ascii_leaf(path->ch + start))
        resident -= 96 + (alias_units(path->ch + start) / 4) * 8;
    return resident;
}
// The reference filesystem keeps a nonresident data attribute even after
// a shrink to zero. The virtual byte pool still charges only logical bytes.
// Use the prospective name during rename notifications.
static u64 rounded_stream(const Name *path, u64 bytes, int nonresident) {
    u64 alignment = nonresident || bytes > resident_limit(path) ? ClusterBytes : 8;
    return (bytes + alignment - 1) & ~(alignment - 1);
}
static u64 stream_allocation(const MemoryFile *file, const Name *path) {
    u64 bytes = file->length > file->reservation ? file->length : file->reservation;
    if (file->growth > bytes)
        bytes = file->growth;
    return rounded_stream(path, bytes, file->nonresident);
}
