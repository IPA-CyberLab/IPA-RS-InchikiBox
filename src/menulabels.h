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
    unsigned width, flags, length, hint, hint_width;
    u16 units[LabelUnits + 1];
} MenuLabel;
typedef struct {
    unsigned count;
    MenuLabel items[BarEntries];
} MenuLabels;
static unsigned label_prefix(MenuLabels *menu, const u8 *src, unsigned n, int popup) {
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
        label->hint = label->hint_width = 0;
        label->width = 18;
        for (unsigned j = 0; j < label->length; j++) {
            u16 c = src[used] | (src[used + 1] << 8);
            if (c == '\t' && popup && j && !label->hint && j + 1 < label->length) {
                label->hint = j + 1;
                label->units[j] = 0;
                label->width += 24;
                used += 2;
                continue;
            }
            if (c < 32 || (c >= 0xd800 && c <= 0xdfff))
                return 0;
            label->units[j] = c;
            unsigned advance = c < 128 ? 8 : 16;
            label->width += advance;
            if (label->hint)
                label->hint_width += advance;
            used += 2;
        }
        label->units[label->length] = 0;
    }
    return used;
}
static int unpack_labels(MenuLabels *menu, const u8 *src, unsigned n) {
    return n && label_prefix(menu, src, n, 0) == n;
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
    if (bar)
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

// One bounded wire message contains the whole open path. The bar itself
// and the first selected row travel separately. Every deeper menu is
// preceded by a one-byte selection, then a complete label list.
enum {
    DropDepth = 8,
    ContextPanel = BarEntries + 1,
    DropCenter = 4,
    DropRight = 8,
    DropMiddle = 16,
    DropBottom = 32,
    DropAlign = DropCenter | DropRight | DropMiddle | DropBottom,
    DropAnchorBytes = 5
};
// Context menus use signed screen coordinates. Only the alignment
// crosses the trust boundary. The compositor calculates all extents.
static int valid_alignment(unsigned flags) {
    return !(flags & ~DropAlign) &&
           (flags & (DropCenter | DropRight)) != (DropCenter | DropRight) &&
           (flags & (DropMiddle | DropBottom)) != (DropMiddle | DropBottom);
}
static PopupBox anchored_drop(const MenuLabels *labels, const u8 *p) {
    PopupBox box = bar_drop_bounds(0, 1, labels, (PopupBox){0});
    int x = (short)(p[0] | (p[1] << 8)), y = (short)(p[2] | (p[3] << 8));
    int width = (int)box.w, height = (int)box.h;
    x -= p[4] & DropCenter ? width / 2 : p[4] & DropRight ? width : 0;
    y -= p[4] & DropMiddle ? height / 2 : p[4] & DropBottom ? height : 0;
    if (x + width > Tiles * Width)
        x = Tiles * Width - width;
    if (y + height > Height)
        y -= height;
    if (y + height > Height)
        y = Height - height;
    box.x = x < 0 ? 0 : x;
    box.y = y < 0 ? 0 : y;
    return box;
}
typedef struct {
    MenuLabels labels;
    PopupBox box;
    unsigned selected;
} MenuPane;
typedef struct {
    unsigned count;
    MenuPane panes[DropDepth];
} MenuPath;
static PopupBox child_drop_bounds(const MenuPane *parent, const MenuLabels *menu, int left) {
    PopupBox box = bar_drop_bounds(0, 1, menu, (PopupBox){0});
    int x = parent->box.x + (int)parent->box.w - 3;
    int y = parent->box.y;
    for (unsigned i = 1; i < parent->selected; i++)
        y += item_spacing(parent->labels.items + i - 1);
    int other = parent->box.x - (int)box.w + 3;
    if (x + (int)box.w > Tiles * Width || (left && other >= 0))
        x = other;
    if (y + (int)box.h > Height)
        y = Height - (int)box.h;
    box.x = x > 0 ? x : 0;
    box.y = y > 0 ? y : 0;
    return box;
}
static int unpack_path(MenuPath *out, const MenuLabels *bar, PopupBox client, unsigned header,
                       unsigned selected, unsigned extra, const u8 *data, unsigned length) {
    if (!header || extra >= DropDepth)
        return 0;
    const u8 *anchor = 0;
    static const MenuLabel popup = {.flags = LabelSub};
    const MenuLabel *parent;
    if (header == ContextPanel) {
        if (length <= DropAnchorBytes || !valid_alignment(data[4]))
            return 0;
        anchor = data;
        data += DropAnchorBytes;
        length -= DropAnchorBytes;
        parent = &popup;
    } else {
        if (header > bar->count)
            return 0;
        parent = &bar->items[header - 1];
    }
    if (parent->flags & LabelDivider)
        return 0;
    out->count = 0;
    if (!length)
        return !selected && !extra;
    int left = 0;
    for (unsigned i = 0; i <= extra; i++) {
        if (!(parent->flags & LabelSub) || (parent->flags & (LabelDisabled | LabelDivider)))
            return 0;
        if (i) {
            if (!length)
                return 0;
            selected = *data++;
            length--;
        }
        MenuPane *pane = out->panes + i;
        unsigned used = label_prefix(&pane->labels, data, length, 1);
        if (!used || selected > pane->labels.count)
            return 0;
        data += used;
        length -= used;
        pane->selected = selected;
        if (selected) {
            parent = pane->labels.items + selected - 1;
            if (parent->flags & LabelDivider)
                return 0;
        } else if (i < extra)
            return 0;
        if (i)
            pane->box = child_drop_bounds(pane - 1, &pane->labels, left);
        else if (anchor)
            pane->box = anchored_drop(&pane->labels, anchor);
        else
            pane->box = bar_drop_bounds(bar, header, &pane->labels, client);
        if (pane->box.h > Height || pane->box.w > Tiles * Width)
            return 0;
        // Choose the side with room for the branch and retain that
        // direction. Flipping every other level hides the first pane.
        left =
            i ? pane->box.x < pane[-1].box.x : 2 * pane->box.x + (int)pane->box.w > Tiles * Width;
        out->count++;
    }
    return !length;
}
