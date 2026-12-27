// Rendering an application label must not require reading the caller's
// address space. Bound the total payload and validate at the receiver.
enum {
    BarEntries = 16,
    LabelUnits = 48,
    LabelDisabled = 1,
    LabelChecked = 2,
    LabelSub = 4,
    LabelDivider = 8,
    LabelRadio = 16,
    LabelDefault = 32
};
typedef struct {
    unsigned width, flags, length;
    u16 units[LabelUnits + 1];
} MenuLabel;
typedef struct {
    unsigned count;
    MenuLabel items[BarEntries];
} MenuLabels;
static int unpack_labels(MenuLabels *menu, const u8 *src, unsigned n) {
    if (!n || src[0] > BarEntries)
        return 0;
    menu->count = src[0];
    unsigned used = 1;
    for (unsigned i = 0; i < menu->count; i++) {
        if (n - used < 2)
            return 0;
        MenuLabel *label = menu->items + i;
        label->flags = src[used++];
        label->length = src[used++];
        if (label->flags & ~63u || label->length > LabelUnits || label->length * 2 > n - used)
            return 0;
        label->width = 18;
        for (unsigned j = 0; j < label->length; j++) {
            u16 c = src[used] | (src[used + 1] << 8);
            if (c < 32 || (c >= 0xd800 && c <= 0xdfff))
                return 0;
            label->units[j] = c;
            label->width += c < 128 ? 8 : 16;
            used += 2;
        }
        label->units[label->length] = 0;
    }
    return used == n;
}
static unsigned item_spacing(const MenuLabel *p) {
    return p->flags & LabelDivider ? 9 : 25;
}
static int bar_index(const MenuLabels *bar, PopupBox client, int x, int y) {
    if ((u32)x - (u32)client.x >= client.w || (u32)client.y - 1 - (u32)y >= menu_height(LogicalDpi))
        return 0;
    int end = client.x;
    for (unsigned i = 0; i < bar->count; ++i) {
        end += (int)bar->items[i].width;
        if (x < end)
            return i + 1;
    }
    return 0;
}
static PopupBox bar_drop_bounds(const MenuLabels *bar, unsigned index, const MenuLabels *menu,
                                PopupBox client) {
    int x = client.x, y = client.y, w = 138, h = 10;
    for (unsigned i = 1; i < index; i++)
        x += (int)bar->items[i - 1].width;
    for (unsigned i = 0; i < menu->count; i++) {
        const MenuLabel *p = menu->items + i;
        h += (int)item_spacing(p);
        if ((int)p->width + 36 > w)
            w = (int)p->width + 36;
    }
    if (y + h > Height && y - (int)menu_height(LogicalDpi) - h >= 0)
        y -= (int)menu_height(LogicalDpi) + h;
    if (x + w > Tiles * Width)
        x = Tiles * Width - w;
    if (y + h > Height)
        y = Height - h;
    return (PopupBox){x < 0 ? 0 : x, y < 0 ? 0 : y, w, h};
}
static unsigned drop_index(const MenuLabels *menu, PopupBox bounds, int x, int y, int *dy) {
    if ((u32)x - (u32)bounds.x >= bounds.w || (u32)y - (u32)bounds.y >= bounds.h)
        return 0;
    int top = bounds.y + 5;
    for (unsigned i = 0; i < menu->count; i++) {
        int h = item_spacing(menu->items + i);
        if (y >= top && y < top + h) {
            if (dy)
                *dy = y - top;
            return i + 1;
        }
        top += h;
    }
    return 0;
}
