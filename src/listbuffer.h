// Fixed-height, string-backed LISTBOX. Keep offsets into a packed pool, not
// guest pointers or addresses into temporary broker buffers. The host only
// touches the pages reached by live rows.
enum {
    ListLimit = 512,
    ListUnits = 49152,
    ListDefaultHeight = 16,
    LNotify = 1,
    LSort = 2,
    LNoRedraw = 4,
    LMulti = 8,
    LStrings = 0x40,
    LFreeHeight = 0x100,
    LWantKeys = 0x400,
    LExtended = 0x800,
    LNoSel = 0x4000
};
typedef struct {
    u64 data;
    u16 offset, length;
    unsigned selected;
} ListItem;
typedef struct {
    int count, current, anchor, caret, top;
    unsigned used, height, extent, dragging, locale, reserved, reserved_bytes;
    ListItem items[ListLimit];
    u16 text[ListUnits];
} ListData;
static void list_reset(ListData *b) {
    if (b->count)
        b->caret = 0;
    b->count = b->used = b->top = b->dragging = 0;
    b->reserved = b->reserved_bytes = 0;
    b->current = -1;
}
static void list_initialize(ListData *b) {
    b->count = b->caret = 0;
    b->anchor = -1;
    list_reset(b);
    b->height = ListDefaultHeight;
    b->extent = 0;
    b->locale = 0;
}
static int list_index(const ListData *b, int i) {
    return (unsigned)i < (unsigned)b->count;
}
static const u16 *list_text(const ListData *b, int i) {
    return b->text + b->items[i].offset;
}
// The fixed backing store guarantees these reservations. Requests are
// relative to occupied storage. Repeating the same hint is idempotent.
static int list_reserve(ListData *b, u64 more, u64 bytes) {
    if (more > (unsigned)(ListLimit - b->count) || bytes > 2 * (ListUnits - b->used))
        return -2;
    if (b->reserved < b->count + more)
        b->reserved = b->count + more;
    if (b->reserved_bytes < b->used * 2 + bytes)
        b->reserved_bytes = b->used * 2 + bytes;
    return b->reserved;
}
static int list_insert(ListData *b, int at, const u16 *text, unsigned n) {
    if (at == -1)
        at = b->count;
    if ((unsigned)at > (unsigned)b->count)
        return -1;
    if (b->count == ListLimit || n >= ListUnits - b->used)
        return -2;
    unsigned growth = b->reserved == (unsigned)b->count ? 32 : 1;
    if (growth > (unsigned)(ListLimit - b->count))
        growth = ListLimit - b->count;
    if (list_reserve(b, growth, 2 * (n + 1)) < 0)
        return -2;
    ListItem *item = b->items + at;
    memmove(item + 1, item, (b->count - at) * sizeof *item);
    *item = (ListItem){.length = n, .offset = b->used};
    if (n)
        memcpy(b->text + b->used, text, n * sizeof *text);
    b->used += n;
    b->text[b->used++] = 0;
    if (at <= b->current)
        ++b->current;
    // The selected item moves with its text. The focus rectangle and
    // selection anchor retain their numeric positions across insertion.
    if (!b->count)
        b->caret = 0;
    ++b->count;
    return at;
}
static int list_delete(ListData *b, int at) {
    if (!list_index(b, at))
        return -1;
    ListItem *item = b->items + at;
    unsigned start = item->offset, size = item->length + 1;
    u16 *p = b->text + start;
    b->used -= size;
    memmove(p, p + size, (b->used - start) * sizeof *p);
    --b->count;
    memmove(item, item + 1, (b->count - at) * sizeof *item);
    for (int i = 0; i < b->count; ++i)
        if (b->items[i].offset > start)
            b->items[i].offset -= size;
    if (b->current == at)
        b->current = -1;
    else if (b->current > at)
        --b->current;
    if (b->caret > 0 && (b->caret == at || b->caret == b->count))
        --b->caret;
    if (b->anchor >= at)
        b->anchor = -1;
    return b->count;
}
static int list_rows(const ListData *b, unsigned height) {
    unsigned rows = height / b->height;
    return rows ? rows : 1;
}
static void list_scroll(ListData *b, int rows, int top) {
    if (top > b->count - rows)
        top = b->count - rows;
    b->top = top > 0 ? top : 0;
}
static void list_reveal(ListData *b, int rows, int index) {
    // LB_SETCARETINDEX can store even an out-of-range signed value.
    // Use the nearest real item only for the geometry calculation.
    if (index >= b->count)
        index = b->count - 1;
    if (index < b->top)
        list_scroll(b, rows, index);
    else if (index >= b->top + rows)
        list_scroll(b, rows, index + 1 - rows);
}
static int list_choose(ListData *b, int first, int last, int selected) {
    if (first < 0 || last < first || !list_index(b, last))
        return -1;
    for (int i = first; i <= last; ++i)
        b->items[i].selected = !!selected;
    return 0;
}
static int list_selected(const ListData *b) {
    int n = 0;
    for (int i = 0; i < b->count; ++i)
        n += b->items[i].selected;
    return n;
}
