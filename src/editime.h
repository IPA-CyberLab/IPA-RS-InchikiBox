// Keep all IME drawing inside the EDIT's own clipped device context.
// Placement is relative to the control, including after the parent moves.
static void paint_edit_composition(GuestWindow *c, EditPosition origin) {
    const ImeState *ic = ime_for_window(c);
    const KanaPhrase *p = &ic->composition;
    unsigned n = p->to[p->count];
    int x = origin.x, y = origin.y, height = ime_height(c, ic);
    if (ic->form.style == ImeRect) {
        if (y + height > ic->form.bottom)
            return;
        while (n && x + (int)edit_ime_width(c, n) > ic->form.right)
            n--;
    }
    int width = edit_ime_width(c, n);
    if (x >= (int)c->box.w || y >= (int)c->box.h || x + width < 0 || y + height < 0)
        return;
    control_fill(c, x, y, width, height, 0xffffff);
    if (n && ic->font.scale.height) {
        Message m = {.op = PaintText, .a = x, .b = y, .c = 0x865415, .value = 1ul << 32};
        scaled_ime(c, ic, n, &m);
        scale_draw(&m, ic->font.scale);
        record_draw(&c->dc, &m);
    } else if (n)
        edit_run(c, p->text, n, x, y, 0x865415, 0);
    if (ic->form.style != ImeRect || y + height < ic->form.bottom)
        control_fill(c, x, y + height, width, 1, 0x865415);
    int cx = x + (int)edit_ime_width(c, edit_ime_cursor(c));
    if (draw_edit_caret(c) && (ic->form.style != ImeRect || cx < ic->form.right))
        control_fill(c, cx, y, 1, height, 0x802400);
}
static void paint_edit_choices(GuestWindow *c, EditPosition caret) {
    const ImeState *ic = ime_for_window(c);
    const ImeForm *f = &ic->candidate;
    KanaCandidates list;
    kana_candidates(&ic->composition, &list);
    int w = c->box.w, h = c->box.h;
    int width = 0, height = 2 + 18 * list.count;
    if (!list.count || height > h)
        return;
    for (unsigned i = 0; i < list.count; i++) {
        int span = 10 + edit_width(0, list.text[i], list.length[i], 0, ~0u);
        if (span > width)
            width = span;
    }
    if (width > w)
        return;
    int x = edit_clamp(f->style ? f->x : caret.x, 0, w - width);
    int y = f->style ? f->y : caret.y + ime_height(c, ic) + 2;
    if (!f->style && y + height > h)
        y = caret.y - height - 1;
    y = edit_clamp(y, 0, h - height);
    if (f->style == ImeExclude && x < f->right && x + width > f->left && y < f->bottom &&
        y + height > f->top) {
        if (f->bottom + height <= h)
            y = f->bottom;
        else if (f->top >= height)
            y = f->top - height;
        else if (f->right + width <= w)
            x = f->right;
        else if (f->left >= width)
            x = f->left - width;
        else
            return;
    }
    control_box(c, x, y, width, height, 0x705f52);
    for (unsigned i = 0; i < list.count; i++) {
        int row = y + 1 + i * 18;
        int active = i == list.selected;
        control_fill(c, x + 1, row, width - 2, 18, active ? 0x854313 : 0xffffff);
        // The candidate list has its own 18-pixel rows.
        control_text_run(c, list.text[i], list.length[i], x + 5, row + 1,
                         active ? 0xffffff : 0x36291f, 0, 0, EditText, standard_scale);
    }
}
static void paint_edit_ime(GuestWindow *c) {
    const ImeState *ic = ime_for_window(c);
    if (!edit_composing(c))
        return;
    EditLine *e = edit_line(c);
    EditPosition p;
    if (ic->form.style) {
        p = edit_ime_origin(c);
    } else if (c->style & EMulti) {
        EditArea a = edit_area(c);
        p = edit_position_in_rows(c, a, edit_map(c, a), e->first);
    } else
        p = edit_position_in_line(c, e->first);
    if (ime_overlay(ic))
        paint_edit_composition(c, p);
    // Never draw candidate text on top of a password field.
    if (ic->visible && !e->password) {
        p.x += edit_ime_width(c, ic->composition.to[ic->composition.target]);
        paint_edit_choices(c, p);
    }
}
