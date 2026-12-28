// Forward-only MS-CFB stream, with a bounded two-sector FAT cache. Every
// sector is reserved in the same bitmap as the metadata. Normal random
// access retains its original prefix and its separate budget.
enum { CfWindow = 65536 };
typedef struct {
    CfbCursor *c;
    CfbChain *chain;
    CfbFetch fetch;
    void *arg;
    unsigned size, at, start, end, sector, next, tags[2];
    int failed;
    u8 fat[2][4096], data[CfWindow];
} CfbSweep;
static int cf_sweep_begin(CfbSweep *s, CfbCursor *c, CfbChain *chain, unsigned size, CfbFetch fetch,
                          void *arg) {
    if (!fetch || size < 4096 || size > c->size || (c->sector != 512 && c->sector != 4096) ||
        chain->length != (size + c->sector - 1) / c->sector || chain->length > c->sectors ||
        chain->used > CfLinks || chain->used > chain->length)
        return 0;
    s->c = c;
    s->chain = chain;
    s->fetch = fetch;
    s->arg = arg;
    s->size = size;
    s->at = s->start = s->end = s->sector = 0;
    s->next = chain->next;
    s->tags[0] = s->tags[1] = CfbFree;
    s->failed = 0;
    return 1;
}
static int cf_sweep_get(CfbSweep *s, unsigned offset, u8 *p, unsigned n) {
    CfbCursor *c = s->c;
    if (!n || n > CfWindow || offset > c->size || n > c->size - offset)
        return 0;
    if (s->fetch(s->arg, offset, p, n) != c->size) {
        c->io = 1;
        return 0;
    }
    return 1;
}
static int cf_sweep_word(CfbSweep *s, u32 sector, u32 *next) {
    CfbCursor *c = s->c;
    if (sector >= c->sectors)
        return 0;
    unsigned index = sector / c->divided;
    if (index >= c->fats)
        return 0;
    unsigned slot = index & 1;
    if (s->tags[slot] != index) {
        if (!cf_sweep_get(s, (c->fat[index] + 1) * c->sector, s->fat[slot], c->sector))
            return 0;
        s->tags[slot] = index;
    }
    *next = decode(s->fat[slot] + 4 * (sector % c->divided), 4);
    return 1;
}
static int cf_sweep_next(CfbSweep *s, u32 sector) {
    CfbCursor *c = s->c;
    CfbChain *chain = s->chain;
    u32 next;
    if (!cf_reserve(c, sector) || !cf_sweep_word(s, sector, &next) ||
        (next != CfbEnd && next >= c->sectors) ||
        ((s->sector + 1 == chain->length) != (next == CfbEnd)))
        return 0;
    u32 n = sector;
    while (cf_take(c->checked, n / c->divided)) {
        n = c->fat[n / c->divided];
        u32 mark;
        if (!cf_sweep_word(s, n, &mark) || mark != CfbFat)
            return 0;
    }
    if (chain->used < CfLinks) {
        chain->ids[chain->used++] = sector;
        chain->next = next;
    }
    s->next = next;
    return 1;
}
static int cf_sweep_fill(CfbSweep *s) {
    CfbCursor *c = s->c;
    CfbChain *ch = s->chain;
    if (s->end >= s->size || s->sector >= ch->length)
        return 0;
    unsigned first = 0, bytes = 0;
    while (bytes < CfWindow && s->sector < ch->length) {
        int known = s->sector < ch->used;
        u32 n = known ? ch->ids[s->sector] : s->next;
        if (!bytes)
            first = n;
        else if (n != first + bytes / c->sector)
            break;
        if (n >= c->sectors || (!known && !cf_sweep_next(s, n)))
            return 0;
        bytes += c->sector;
        s->sector++;
    }
    if (bytes > s->size - s->end)
        bytes = s->size - s->end;
    s->start = s->end;
    s->end += bytes;
    return cf_sweep_get(s, (first + 1) * c->sector, s->data, bytes);
}
static int cf_sweep_read(CfbSweep *s, unsigned offset, u8 *dest, unsigned n) {
    if (s->failed || offset < s->at || offset > s->size || n > s->size - offset)
        return 0;
    while (n) {
        while (offset >= s->end) {
            if (!cf_sweep_fill(s)) {
                s->failed = 1;
                return 0;
            }
        }
        unsigned copy = s->end - offset;
        if (copy > n)
            copy = n;
        memcpy(dest, s->data + (offset - s->start), copy);
        dest += copy;
        offset += copy;
        n -= copy;
    }
    s->at = offset;
    return 1;
}
