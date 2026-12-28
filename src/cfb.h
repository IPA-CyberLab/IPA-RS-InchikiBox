// Read the flat root storage of a bounded MS-CFB image in the worker.
// No directory offsets or sector indices from the file escape this reader.
enum {
    CfbBytes = 32768,
    CfbEntries = 64,
    CfbSectors = CfbBytes / 512,
    CfbMinis = CfbBytes / 64,
    CfbEnd = 0xfffffffeu,
    CfbFree = 0xffffffffu,
    CfbFat = 0xfffffffdu
};
typedef struct {
    const u8 *name;
    u32 offset, size;
} CfbStream;
typedef struct {
    const u8 *file, *fat;
    u32 sectors, sector, entries, dirs, count, bytes, rootSize, miniCount;
    u8 taken[CfbSectors], miniTaken[CfbMinis], seen[CfbEntries];
    const u8 *dir[CfbSectors], *root[CfbSectors], *mini[CfbSectors];
    CfbStream stream[CfbEntries];
    u8 data[CfbBytes];
} Cfb;
static const u8 *cfb_sector(Cfb *c, u32 *number) {
    u32 n = *number;
    if (n >= c->sectors || c->taken[n])
        return 0;
    c->taken[n] = 1;
    *number = decode(c->fat + n * 4, 4);
    return c->file + (n + 1) * c->sector;
}
static int cfb_collect(Cfb *c, u32 n, const u8 **out, unsigned count) {
    if (count > c->sectors)
        return 0;
    while (count--) {
        const u8 *p = cfb_sector(c, &n);
        if (!p)
            return 0;
        *out++ = p;
    }
    return n == CfbEnd;
}
static const u8 *cfb_directory(Cfb *c, u32 id) {
    return c->dir[128 * id / c->sector] + (128 * id % c->sector);
}
static const u8 *cfb_mini_sector(Cfb *c, u32 *number) {
    u32 n = *number;
    if (n >= c->rootSize / 64 || n >= c->miniCount || c->miniTaken[n])
        return 0;
    c->miniTaken[n] = 1;
    *number = decode(c->mini[4 * n / c->sector] + 4 * n % c->sector, 4);
    return c->root[64 * n / c->sector] + 64 * n % c->sector;
}
static int cfb_stream(Cfb *c, const u8 *entry) {
    u64 length = decode(entry + 120, 8);
    if (length > CfbBytes - c->bytes)
        return 0;
    CfbStream *s = &c->stream[c->count++];
    *s = (CfbStream){entry, c->bytes, length};
    unsigned unit = length < 4096 ? 64 : c->sector;
    u32 n = decode(entry + 116, 4);
    while (length) {
        const u8 *chunk = unit == 64 ? cfb_mini_sector(c, &n) : cfb_sector(c, &n);
        if (!chunk)
            return 0;
        u32 used = length < unit ? length : unit;
        memcpy(c->data + c->bytes, chunk, used);
        c->bytes += used;
        length -= used;
    }
    return !s->size || n == CfbEnd;
}
static int cfb_zeros(const u8 *p, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        if (p[i])
            return 0;
    return 1;
}
static int cfb_valid_name(const u8 *p) {
    unsigned n = decode(p + 64, 2);
    if (n < 4 || n > 64 || n % 2 || decode(p + n - 2, 2))
        return 0;
    for (unsigned i = 0; i < n - 2; i += 2) {
        u16 ch = decode(p + i, 2);
        // Limit sorting to ASCII, MSI compression codes and uncased kana/ideographs.
        if (!ch || ch == ':' || ch == '!' || ch == '/' || ch == '\\' ||
            (ch >= 128 && !(ch >= 0x3800 && ch <= 0x4840) && !(ch >= 0x3041 && ch <= 0x30ff) &&
             !(ch >= 0x4e00 && ch <= 0x9fff)))
            return 0;
    }
    return 1;
}
static unsigned cfb_upper(unsigned c) {
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}
static int cfb_less(const u8 *a, const u8 *b) {
    unsigned size = decode(a + 64, 2);
    if (size != decode(b + 64, 2))
        return size < decode(b + 64, 2);
    for (unsigned i = 0; i < size - 2; i += 2) {
        unsigned x = cfb_upper(decode(a + i, 2)), y = cfb_upper(decode(b + i, 2));
        if (x != y)
            return x < y;
    }
    return 0;
}
static int cfb_visit(Cfb *c, u32 id, const u8 *low, const u8 *high, int parent_red) {
    if (id == CfbFree)
        return 1;
    if (!id || id >= c->entries || c->seen[id])
        return 0;
    c->seen[id] = 1;
    const u8 *p = cfb_directory(c, id);
    if (p[66] != 2 || p[67] > 1 || (parent_red && !p[67]) || !cfb_valid_name(p) ||
        decode(p + 76, 4) != CfbFree || !cfb_zeros(p + 80, 36) || (low && !cfb_less(low, p)) ||
        (high && !cfb_less(p, high)))
        return 0;
    return cfb_stream(c, p) && cfb_visit(c, decode(p + 68, 4), low, p, !p[67]) &&
           cfb_visit(c, decode(p + 72, 4), p, high, !p[67]);
}
static int cfb_read(Cfb *c, const u8 *p, u32 length) {
    memset(c, 0, sizeof(*c));
    if (length < 512 || length > CfbBytes || decode(p, 8) != 0xe11ab1a1e011cfd0ull ||
        !cfb_zeros(p + 8, 16) || decode(p + 28, 2) != 0xfffe || decode(p + 32, 2) != 6 ||
        !cfb_zeros(p + 34, 6) || decode(p + 56, 4) != 4096)
        return 0;
    unsigned version = decode(p + 26, 2);
    if ((version != 3 && version != 4) || decode(p + 30, 2) != (version == 3 ? 9 : 12))
        return 0;
    c->sector = version == 3 ? 512 : 4096;
    if (length % c->sector || length < 3 * c->sector || !cfb_zeros(p + 512, c->sector - 512))
        return 0;
    c->file = p;
    c->sectors = length / c->sector - 1;
    // One FAT covers the entire admitted file, no out-of-line DIFAT needed.
    unsigned fat = decode(p + 76, 4);
    if (fat >= c->sectors || decode(p + 44, 4) != 1 || decode(p + 68, 4) != CfbEnd ||
        decode(p + 72, 4))
        return 0;
    for (unsigned i = 80; i < 512; i += 4)
        if (decode(p + i, 4) != CfbFree)
            return 0;
    c->fat = p + (fat + 1) * c->sector;
    if (decode(c->fat + 4 * fat, 4) != CfbFat)
        return 0;
    c->taken[fat] = 1;
    u32 n = decode(p + 48, 4);
    while (n != CfbEnd) {
        const u8 *d = cfb_sector(c, &n);
        if (!d || c->entries + c->sector / 128 > CfbEntries)
            return 0;
        c->dir[c->dirs++] = d;
        c->entries += c->sector / 128;
    }
    if (!c->dirs || decode(p + 40, 4) != (version == 3 ? 0 : c->dirs))
        return 0;
    const u8 *r = cfb_directory(c, 0);
    const u16 name[] = u"Root Entry";
    if (decode(r + 64, 2) != sizeof(name) || r[66] != 5 || r[67] > 1 ||
        decode(r + 68, 4) != CfbFree || decode(r + 72, 4) != CfbFree)
        return 0;
    for (unsigned i = 0; i < sizeof(name); i += 2)
        if (decode(r + i, 2) != name[i / 2])
            return 0;
    unsigned mini = decode(p + 64, 4);
    if (!cfb_collect(c, decode(p + 60, 4), c->mini, mini))
        return 0;
    c->miniCount = mini * (c->sector / 4);
    u64 size = decode(r + 120, 8);
    if (size > CfbBytes || size % 64 ||
        !cfb_collect(c, decode(r + 116, 4), c->root, (size + c->sector - 1) / c->sector))
        return 0;
    c->rootSize = size;
    if (!cfb_visit(c, decode(r + 76, 4), 0, 0, 0))
        return 0;
    for (unsigned i = 1; i < c->entries; i++)
        if (!c->seen[i] && cfb_directory(c, i)[66])
            return 0;
    for (unsigned i = 0; i < c->sectors; i++)
        if (!c->taken[i] && decode(c->fat + i * 4, 4) != CfbFree)
            return 0;
    return 1;
}
