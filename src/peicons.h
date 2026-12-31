#pragma once
// A resource-only PE is a data file. It never enters the module list.
// In this profile the root contains only numeric RT_ICON / RT_GROUP_ICON
// entries, with one group and a single language per image.
enum { IconImages = 32 };
typedef struct {
    u32 id, language, rva, bytes;
} IconLeaf;
typedef struct {
    LinkInput *in;
    unsigned base, size, used;
    struct {
        unsigned start, end;
    } spans[3 + 3 * (IconImages + 1)];
} IconDirectory;
// Validate the complete occupied range, even when the caller only reads
// a header. An image may not alias another image or directory metadata.
static int icon_range(IconDirectory *d, unsigned at, unsigned bytes) {
    if ((at & 3) || !bytes || at > d->size || bytes > d->size - at ||
        d->used >= sizeof d->spans / sizeof *d->spans)
        return 0;
    for (unsigned i = 0; i < d->used; ++i)
        if (at < d->spans[i].end && d->spans[i].start < at + bytes)
            return 0;
    d->spans[d->used].start = at;
    d->spans[d->used++].end = at + bytes;
    return 1;
}
static int icon_metadata(IconDirectory *d, unsigned at, u8 *p, unsigned n) {
    return at <= d->size && n <= d->size - at && link_fetch(d->in, (u64)d->base + at, p, n);
}
typedef struct {
    u32 id, offset;
} IconRow;
static unsigned icon_table(IconDirectory *d, unsigned at, int branch, IconRow *rows, unsigned cap) {
    u8 h[16], raw[8 * IconImages];
    if (!icon_metadata(d, at, h, 16) || decode(h + 12, 2))
        return 0;
    unsigned n = decode(h + 14, 2);
    if (!n || n > cap || n > IconImages || !icon_range(d, at, 16 + 8 * n) ||
        !icon_metadata(d, at + 16, raw, 8 * n))
        return 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned id = decode(raw + i * 8, 4), child = decode(raw + i * 8 + 4, 4);
        if (id > 65535 || (i && id <= rows[i - 1].id) || !!(child & ResourceFlag) != branch)
            return 0;
        rows[i] = (IconRow){id, child & ~ResourceFlag};
    }
    return n;
}
static int icon_leaf(IconDirectory *d, const IconRow *row, IconLeaf *leaf) {
    IconRow language;
    u8 entry[16];
    if (!icon_table(d, row->offset, 0, &language, 1) || !icon_range(d, language.offset, 16) ||
        !icon_metadata(d, language.offset, entry, 16) || decode(entry + 12, 4))
        return 0;
    unsigned rva = decode(entry, 4), bytes = decode(entry + 4, 4);
    if (rva < d->base || !icon_range(d, rva - d->base, bytes))
        return 0;
    *leaf = (IconLeaf){row->id, language.id, rva, bytes};
    return 1;
}
static int icon_dib32(LinkInput *in, const IconLeaf *leaf, const u8 *item) {
    // A zero dimension in an icon entry denotes 256. The DIB height
    // covers the color bitmap and the following monochrome AND mask.
    unsigned w = item[0] ? item[0] : 256, h = item[1] ? item[1] : 256;
    unsigned bytes = 4 * w * h, mask = 4 * ((w + 31) / 32) * h;
    u8 header[40];
    if (item[2] || item[3] || decode(item + 4, 2) != 1 || decode(item + 6, 2) != 32 ||
        decode(item + 8, 4) != leaf->bytes || leaf->bytes != sizeof header + bytes + mask ||
        !link_fetch(in, leaf->rva, header, sizeof header))
        return 0;
    unsigned stored = decode(header + 20, 4);
    return decode(header, 4) == 40 && decode(header + 4, 4) == w &&
           decode(header + 8, 4) == 2 * h && decode(header + 12, 2) == 1 &&
           decode(header + 14, 2) == 32 && !decode(header + 16, 4) &&
           (!stored || stored == bytes || stored == bytes + mask) && !decode(header + 32, 4);
}
typedef struct {
    unsigned rva, width, height;
} IconBitmap;
typedef struct {
    unsigned id, count;
    IconBitmap images[IconImages];
} IconGroup;
static IconBitmap icon_bitmap(unsigned rva, const u8 *p) {
    return (IconBitmap){rva, p[0] ? p[0] : 256, p[1] ? p[1] : 256};
}
static int read_icon_resources(LinkInput *in, unsigned length, IconGroup *out) {
    LinkImageHeader head;
    if (!link_header(in, length, &head) || in->count != 1 || !(decode(head.bytes + 22, 2) & 2) ||
        decode(head.bytes + 40, 4) || decode(head.bytes + 28, 4))
        return 0;
    const u8 *directories = head.bytes + head.directories;
    for (unsigned i = 0; i < 16; ++i)
        if (i != 2 && decode(directories + 8 * i, 8))
            return 0;
    IconDirectory dir = {
        .in = in, .base = decode(directories + 16, 4), .size = decode(directories + 20, 4)};
    const LinkSection *s = in->section;
    if (s->flags != 0x40000040 || !dir.base || s->va != dir.base || s->size < dir.size ||
        s->size != length - s->offset)
        return 0;
    IconRow kinds[2], images[IconImages], group;
    IconLeaf index;
    if (icon_table(&dir, 0, 1, kinds, 2) != 2 || kinds[0].id != 3 || kinds[1].id != 14 ||
        !icon_table(&dir, kinds[1].offset, 1, &group, 1) || !icon_leaf(&dir, &group, &index))
        return 0;
    unsigned n = icon_table(&dir, kinds[0].offset, 1, images, IconImages);
    u8 list[6 + IconImages * 14];
    if (!n || index.bytes != 6 + 14 * n || !link_fetch(in, index.rva, list, index.bytes) ||
        decode(list, 4) != 0x10000 || decode(list + 4, 2) != n)
        return 0;
    unsigned seen = 0;
    for (unsigned i = 0; i < n; ++i) {
        const u8 *item = list + 6 + 14 * i;
        unsigned id = decode(item + 12, 2), j = 0;
        while (j < n && images[j].id != id)
            ++j;
        IconLeaf leaf;
        if (j == n || (seen & (1u << j)) || !icon_leaf(&dir, images + j, &leaf) ||
            leaf.language != index.language || !icon_dib32(in, &leaf, item))
            return 0;
        seen |= 1u << j;
        if (out)
            out->images[i] = icon_bitmap(leaf.rva, item);
    }
    if (out) {
        out->id = group.id;
        out->count = n;
    }
    return 1;
}
static int icon_resource_file(LinkInput *in, unsigned length) {
    return read_icon_resources(in, length, 0);
}
