static void paint_combo(GuestWindow *c) {
    ComboData *d = combo_data(c);
    ListData *b = &d->list;
    FontScale scale = control_scale(c);
    int w = c->box.w, h = c->box.h, focused = window.focused == c->hwnd;
    u32 border = focused ? 0x865415 : 0xc4b7ab;
    control_fill(c, 0, 0, w, h, c->disabled ? 0xf1eee8 : 0xffffff);
    if (list_index(b, b->current)) {
        if (focused && !d->open)
            control_fill(c, 2, 2, w - 21, h - 4, 0x865415);
        control_run(c, list_text(b, b->current), b->items[b->current].length, 4,
                    h > scale.height ? (h - scale.height) / 2 : 0,
                    c->disabled           ? 0x968e85
                    : focused && !d->open ? 0xffffff
                                          : 0x36291f,
                    scale);
    }
    control_fill(c, w - 18, 1, 17, h - 2, 0xf1eee8);
    for (int i = 0; i < 4; i++)
        control_fill(c, w - 13 + i, h / 2 + (d->open ? 1 - i : i - 2), 7 - 2 * i, 1, border);
    control_box(c, 0, 0, w, h, border);
}
// Render the temporary menu immediately before publishing. Reuse the
// control's view while its regular DC is closed. No pending invalid region
// is consumed and the application cannot obtain the temporary DC.
static void draw_transient(void) {
    GuestWindow *c = dropped_combo();
    if (!desktop || !c || c->dc.id)
        return;
    PopupBox r = combo_menu(c);
    if (!r.w || !r.h)
        return;
    flush_draw();
    unsigned view = view_index(c);
    Message start = {.op = StartClip,
                     .view = view,
                     .a = TransientDC | (r.w << 4) | (r.h << 16),
                     .b = r.x,
                     .c = r.y,
                     .value = pack_region(0, 0, r.w, r.h)};
    rpc(&start);
    GuestWindow menu = {.box = r};
    menu.dc.screen = view + 1;
    ComboData *d = combo_data(c);
    ListData *b = &d->list;
    FontScale scale = control_scale(c);
    control_fill(&menu, 0, 0, r.w, r.h, 0xffffff);
    int highlight = list_index(b, d->hot) ? d->hot : b->current;
    int y = 1, h = b->height;
    for (int i = b->top; i < b->count && y < (int)r.h - 1; i++, y += h) {
        if (i == highlight)
            control_fill(&menu, 1, y, (int)r.w - 2, h, 0x865415);
        control_run(&menu, list_text(b, i), b->items[i].length, 4,
                    y + (h > scale.height ? (h - scale.height) / 2 : 0),
                    i == highlight ? 0xffffff : 0x36291f, scale);
    }
    control_box(&menu, 0, 0, r.w, r.h, 0x865415);
    flush_draw();
    Message close = {.op = StopClip, .view = view};
    rpc(&close);
}
