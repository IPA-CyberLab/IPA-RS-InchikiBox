// Check one named direct export as data. This is intentionally independent
// of the PE32+ loader. A PE32 record never creates an executable mapping.
static int link_region(LinkInput *in, u64 rva, unsigned bytes, int code) {
    if (!bytes)
        return 0;
    for (unsigned i = 0; i < in->count; i++) {
        const LinkSection *s = in->section + i;
        if (rva < s->va || rva - s->va >= s->size)
            continue;
        if (bytes > s->size - (rva - s->va))
            return 0;
        if (code)
            return (s->flags & 0xa0000000u) == 0x20000000u;
        return (s->flags & 0x20000000u) == 0;
    }
    return 0;
}
static int link_compare(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return (int)(u8)*a - (int)(u8)*b;
}
static int link_direct_export(LinkInput *in, u64 dir, const char *wanted, unsigned machine) {
    unsigned base = (u32)dir, bytes = dir >> 32;
    u8 header[40], cell[4];
    if (!base || bytes < sizeof header || !link_region(in, base, bytes, 0) ||
        !link_fetch(in, base, header, sizeof header))
        return 0;
    unsigned bias = decode(header + 16, 4), n = decode(header + 20, 4);
    unsigned names = decode(header + 24, 4), targets = decode(header + 28, 4);
    unsigned pointers = decode(header + 32, 4), ids = decode(header + 36, 4);
    // This profile bounds both the work and the ordinal range. There
    // may be unnamed functions or multiple names for a function.
    if (!n || n > 4096 || !names || names > 4096 || bias > 65536u - n ||
        !link_region(in, targets, 4 * n, 0) || !link_region(in, pointers, 4 * names, 0) ||
        !link_region(in, ids, 2 * names, 0))
        return 0;
    char previous[128] = {0}, name[128];
    int found = 0;
    for (unsigned i = 0; i < names; i++) {
        if (!link_fetch(in, (u64)pointers + i * 4, cell, 4) ||
            !link_word(in, decode(cell, 4), name, 0) || link_compare(previous, name) >= 0 ||
            !link_fetch(in, (u64)ids + i * 2, cell, 2))
            return 0;
        unsigned index = decode(cell, 2);
        if (index >= n)
            return 0;
        unsigned j = 0;
        do {
            previous[j] = name[j];
        } while (name[j++]);
        if (link_compare(wanted, name))
            continue;
        if (!link_fetch(in, (u64)targets + 4 * index, cell, 4))
            return 0;
        unsigned address = decode(cell, 4);
        // A target inside the export directory is a forwarder string.
        if ((address >= base && address - base < bytes) ||
            (machine == 0xaa64 && (address & 3)) ||
            !link_region(in, address, machine == 0xaa64 ? 4 : 1, 1))
            return 0;
        found = 1;
    }
    return found;
}
