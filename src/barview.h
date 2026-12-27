// Only the broker draws guest labels. Clip the bar to the owner's
// frame. A drop-down additionally requires pointer and keyboard capture.
static MenuLabels window_bars[Clients];
static struct {
    unsigned owner, index, selected;
    MenuLabels choices;
} dropped;
static int bar_visible(unsigned owner) {
    return dropped.owner == owner + 1 && keyboard_owner == owner + 1 &&
           capture_owner == owner + 1 && popup_shown[owner] && !popup_disabled[owner] &&
           dropped.index && dropped.index <= window_bars[owner].count;
}
static void draw_bar(u8 *line, int row, unsigned owner, PopupBox client) {
    int h = menu_height(LogicalDpi), dy = row - client.y + h;
    if (dy < 0 || dy >= h || !font_data)
        return;
    int x = client.x, end = x + (int)client.w;
    if (end > Tiles * Width)
        end = Tiles * Width;
    for (int at = x > 0 ? x : 0; at < end; at++)
        title_pixel(line, at, dy == h - 1 ? 0xc1cfd1 : 0xf8fbfb);
    MenuLabels *list = window_bars + owner;
    for (unsigned i = 0; i < list->count && x < end; i++) {
        MenuLabel *label = list->items + i;
        int right = x + (int)label->width;
        int active = bar_visible(owner) && dropped.index == i + 1;
        int clip = right < end ? right : end;
        if (active)
            for (int at = x > 0 ? x : 0; at < clip; at++)
                title_pixel(line, at, 0x1d6572);
        menu_line_text(line, x + 9, clip, dy - 2, label->units,
                       label->flags & LabelDisabled ? 0x85979a
                       : active                     ? 0xffffff
                                                    : 0x123b47);
        x = right;
    }
}
static void draw_drop(u8 *line, int row) {
    if (!dropped.owner || !dropped.choices.count || !bar_visible(dropped.owner - 1) || !font_data)
        return;
    unsigned owner = dropped.owner - 1;
    PopupBox box =
        bar_drop_bounds(window_bars + owner, dropped.index, &dropped.choices, popup_client(owner));
    if ((unsigned)(row - box.y) >= box.h)
        return;
    int left = box.x, end = left + (int)box.w, dy = 0;
    unsigned choice = drop_index(&dropped.choices, box, left, row, &dy);
    int active = choice && choice == dropped.selected;
    const MenuLabel *label = choice ? dropped.choices.items + choice - 1 : 0;
    unsigned flags = label ? label->flags : 0;
    u32 ink = flags & LabelDisabled ? 0x7c8e98 : active ? 0xffffff : 0x163f4b;
    for (int x = left; x < end; x++) {
        int edge = x == left || x + 1 == end || row == box.y || row + 1 == box.y + (int)box.h;
        u32 fill = active && x >= left + 4 && x < end - 4
                       ? (flags & LabelDisabled ? 0xe2eced : 0x1d6572)
                       : 0xfbfdfd;
        if ((flags & LabelDivider) && dy == 4 && x >= left + 10 && x < end - 10)
            fill = 0xc5d3d7;
        if (flags & LabelChecked) {
            int a = x - left - 16, b = dy - 12;
            if ((flags & LabelRadio)
                    ? a * a + b * b <= 10
                    : (a >= -4 && a <= -1 && b == a + 4) || (a >= -1 && a <= 5 && b == 2 - a))
                fill = ink;
        }
        if ((flags & LabelSub) && x >= end - 14 && x <= end - 10 &&
            (dy == 12 + (end - 10 - x) || dy == 12 - (end - 10 - x)))
            fill = ink;
        title_pixel(line, x, edge ? 0x315865 : fill);
    }
    if (label && !(flags & LabelDivider)) {
        menu_line_text(line, left + 31, end - 20, dy - 4, label->units, ink);
        if (flags & LabelDefault)
            menu_line_text(line, left + 32, end - 20, dy - 4, label->units, ink);
    }
}
