// All rectangles and glyph runs stay in the child DC. Skip hidden glyphs
// before constructing a broker message, even on a very long logical line.
static int edit_row_run(GuestWindow *c, const u16 *s, unsigned n, EditArea a, int origin, int x,
                        int y, u32 color, int selected) {
    const EditTabs *tabs = &edit_line(c)->tabs;
    unsigned start = 0;
    int run = x;
    for (unsigned i = 0; i < n;) {
        EditGlyph g = edit_cell(s + i, n - i, 0, tabs->cell);
        int tab = s[i] == 9;
        int step = tab ? (int)edit_tab(tabs, x - origin) : (int)g.width;
        int visible = x >= a.x && x + step <= a.right;
        if (tab || !visible) {
            if (start < i)
                edit_run(c, s + start, i - start, run, y, color, selected);
            if (x + step > a.right)
                return a.right + 1;
            if (tab && selected && visible)
                control_fill(c, x, y, step, control_scale(c).height, 0x854313);
            start = i + g.count;
            run = x + step;
        }
        x += step;
        i += g.count;
    }
    if (start < n)
        edit_run(c, s + start, n - start, run, y, color, selected);
    return x;
}
static void paint_edit_rows(GuestWindow *c, u32 color, int focus) {
    const ImeState *ic = ime_for_window(c);
    EditLine *e = edit_line(c);
    EditVersion *v = edit_version(e);
    EditArea a = edit_area(c);
    const EditRows *map = edit_map(c, a);
    unsigned cursor = edit_row_number(map, e->caret);
    int show = focus || (c->style & EKeepSelection);
    int height = control_scale(c).height;
    int composing = edit_composing(c) && !ime_overlay(ic);
    for (unsigned k = e->top; k < map->count && k < e->top + a.lines; k++) {
        EditRow row = map->rows[k];
        unsigned first = edit_clamp(e->first, row.first, row.end);
        unsigned last = edit_clamp(e->last, row.first, row.end);
        int origin = a.x + edit_alignment(c, a, row) - (int)e->hscroll;
        int y = a.y + height * (int)(k - e->top);
        int x = edit_row_run(c, v->value + row.first, first - row.first, a, origin, origin, y,
                             color, 0);
        int caret = x;
        if (composing) {
            if (k == edit_row_number(map, e->first)) {
                int start = x;
                x = edit_row_run(c, ic->composition.text, ic->composition.to[ic->composition.count],
                                 a, origin, x, y, 0x865415, 0);
                int left = edit_clamp(start, a.x, a.right);
                int right = edit_clamp(x, a.x, a.right);
                if (left < right)
                    control_fill(c, left, y + height - 1, right - left, 1, 0x865415);
                caret = x;
            }
        } else {
            x = edit_row_run(c, v->value + first, last - first, a, origin, x, y,
                             show ? 0xffffff : color, show);
        }
        edit_row_run(c, v->value + last, row.end - last, a, origin, x, y, color, 0);
        if (focus && e->first == e->last && draw_edit_caret(c) &&
            !(edit_composing(c) && ime_overlay(ic))) {
            int cx = queue_caret.control ? queue_caret.x : caret;
            if ((queue_caret.control ? queue_caret.y == y : k == cursor) && cx >= a.x &&
                cx < a.right)
                control_fill(c, cx, y, 1, height, 0x802400);
        }
    }
}
static unsigned edit_pointer_at(GuestWindow *c, u64 l) {
    return c->style & EMulti ? edit_hit(c, (short)l, (short)(l >> 16), 0) : edit_at_x(c, (short)l);
}
