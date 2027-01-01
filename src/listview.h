// Render only visible items through the same clipped DC as the other
// child controls. Keep the focus rectangle separate from selection.
static void paint_list(GuestWindow *c) {
    ListData *b = list_data(c);
    FontScale scale = control_scale(c);
    int w = c->box.w, h = c->box.h;
    int height = b->height;
    int focus = window.focused == c->hwnd;
    u32 background = c->disabled ? 0xf1eee8 : 0xffffff;
    int y = 0;
    for (int i = b->top; i < b->count && y < h; ++i, y += height) {
        int selected = multi_list(c) ? (int)b->items[i].selected : b->current == i;
        if (c->style & LNoSel)
            selected = 0;
        // Paint in order so a row shorter than the font clips the previous
        // glyphs at the next row boundary, including the final empty area.
        u32 fill = selected ? (c->disabled ? 0xb9b3af : 0x865415) : background;
        control_fill(c, 0, y, w, height, fill);
        control_run(c, list_text(b, i), b->items[i].length, 3,
                    y + (height > scale.height ? (height - scale.height) / 2 : 0),
                    selected      ? 0xffffff
                    : c->disabled ? 0x968e85
                                  : 0x36291f,
                    scale);
        if (focus && b->caret == i)
            control_box(c, 0, y, w, height, selected ? 0xe5b97d : 0x865415);
    }
    control_fill(c, 0, y, w, h - y, background);
}
