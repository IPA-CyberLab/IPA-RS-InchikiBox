#include "editrows.h"
// The worker executes only one UI operation at a time. Cache the most
// recent layout, not an EditCapacity-sized index per control. Pointers to
// this cache must never survive a call to a guest window procedure.
typedef struct {
    int x, y, right, bottom;
    unsigned width, height, lines;
} EditArea;
static unsigned edit_advance(const EditTabs *tabs, const u16 *s, unsigned units, unsigned x);
static int edit_horizontal(GuestWindow *c) {
    return (c->style & EAutoH) && !(c->style & 3);
}
static int edit_clamp(long n, int min, int max) {
    return n < min ? min : n > max ? max : (int)n;
}
static EditArea edit_area(GuestWindow *c) {
    EditLine *e = edit_line(c);
    // The border consumes two pixels on each edge at the current
    // desktop DPI. An explicit formatting rectangle replaces the old
    // inset from margins. Subsequent margin changes move its edges.
    int inset = c->style & StyleBorder ? 2 : 0;
    int w = c->box.w, h = c->box.h;
    long left = e->custom ? (long)e->area[0] - e->rect_left : 0;
    long limit = e->custom ? (long)e->area[2] + e->rect_right : w;
    int x = edit_clamp(left + inset + e->left, 0, w);
    int y = edit_clamp((long)e->area[1] + inset, 0, h);
    int right = edit_clamp(limit - inset - e->right, x, w);
    int bottom = edit_clamp((e->custom ? (long)e->area[3] : h) - inset, y, h);
    int height = control_scale(c).height;
    unsigned lines = (bottom - y) / height;
    if (lines)
        bottom = y + lines * height;
    return (EditArea){x, y, right, bottom, right - x, bottom - y, lines ? lines : 1};
}
// Try the complete replacement before modifying history. A line break
// may be formed or removed on either side of the inserted text.
static int edit_fits(GuestWindow *c, unsigned start, unsigned end, const u16 *text,
                     unsigned count) {
    EditVersion *scratch = &text_work->draft;
    EditArea a = edit_area(c);
    const EditVersion *v = edit_version(edit_line(c));
    scratch->length = start + count + v->length - end;
    memcpy(scratch->value, v->value, start * 2);
    memcpy(scratch->value + start, text, count * 2);
    memcpy(scratch->value + start + count, v->value + end, (v->length - end + 1) * 2);
    return edit_build_rows(0, scratch, a.width, edit_horizontal(c) ? 0 : edit_advance,
                           &edit_line(c)->tabs, a.lines) <= a.lines;
}
static const EditRows *edit_wrapped_rows(GuestWindow *c, unsigned wrap) {
    EditRows *map = &control_storage->map;
    static u64 hwnd;
    static unsigned revision, width;
    EditLine *e = edit_line(c);
    // Changing only the margins moves the text immediately. The
    // existing line starts survive until text, tabs or layout change.
    if (e->margin_wrap && e->margin_revision == e->revision && e->margin_client == c->box.w)
        wrap = e->margin_wrap - 1;
    unsigned target = edit_horizontal(c) ? ~0u : wrap;
    if (hwnd != c->hwnd || revision != e->revision || width != target || !map->count) {
        edit_rows(map, edit_version(e), wrap, edit_horizontal(c) ? 0 : edit_advance, &e->tabs);
        hwnd = c->hwnd;
        revision = e->revision;
        width = target;
    }
    return map;
}
static const EditRows *edit_map(GuestWindow *c, EditArea area) {
    EditLine *e = edit_line(c);
    const EditRows *map = edit_wrapped_rows(c, area.width);
    e->top = edit_min(e->top, map->count - 1);
    if (!edit_horizontal(c))
        e->hscroll = 0;
    return map;
}
static unsigned edit_distance(EditLine *e, EditRow row, unsigned index) {
    const EditVersion *v = edit_version(e);
    unsigned x = 0;
    for (unsigned i = row.first; i < edit_min(index, row.end);) {
        unsigned next = edit_next(v, i);
        x += edit_advance(&e->tabs, v->value + i, next - i, x);
        i = next;
    }
    return x;
}
static int edit_alignment(GuestWindow *c, EditArea a, EditRow row) {
    if (!(c->style & 3))
        return 0;
    unsigned w = edit_distance(edit_line(c), row, row.end);
    if (w >= a.width)
        return 0;
    return (a.width - w) / ((c->style & 1) ? 2 : 1);
}
static unsigned edit_column(EditLine *e, EditRow row, int target) {
    const EditVersion *v = edit_version(e);
    unsigned x = 0;
    for (unsigned i = row.first; i < row.end;) {
        unsigned next = edit_next(v, i);
        unsigned width = edit_advance(&e->tabs, v->value + i, next - i, x);
        if (target < (int)(x + (width + 1) / 2))
            return i;
        x += width;
        i = next;
    }
    return row.end;
}
static unsigned edit_hit(GuestWindow *c, int x, int y, unsigned *number) {
    EditLine *e = edit_line(c);
    EditArea a = edit_area(c);
    const EditRows *map = edit_map(c, a);
    int dy = y <= a.y ? -1 : (y - a.y) / control_scale(c).height;
    unsigned k = edit_clamp((long)e->top + dy, 0, map->count - 1);
    if (number)
        *number = k;
    EditRow row = map->rows[k];
    return edit_column(e, row, x - a.x + (int)e->hscroll - edit_alignment(c, a, row));
}
static void edit_follow(GuestWindow *c) {
    EditLine *e = edit_line(c);
    EditArea a = edit_area(c);
    const EditRows *map = edit_map(c, a);
    unsigned index = edit_row_number(map, e->caret);
    if (index < e->top)
        e->top = index;
    if (index >= e->top + a.lines)
        e->top = index + 1 - a.lines;
    if (edit_horizontal(c)) {
        unsigned x = edit_distance(e, map->rows[index], e->caret);
        if (x < e->hscroll)
            e->hscroll = x;
        if (a.width && x >= e->hscroll + a.width)
            e->hscroll = x + 1 - a.width;
    }
}
static unsigned edit_vertical(GuestWindow *c, unsigned key, int ctrl) {
    EditLine *e = edit_line(c);
    const EditVersion *v = edit_version(e);
    EditArea a = edit_area(c);
    const EditRows *map = edit_map(c, a);
    unsigned k = edit_row_number(map, e->caret);
    EditRow row = map->rows[k];
    if (key == 35)
        return ctrl ? v->length : row.end;
    if (key == 36)
        return ctrl ? 0 : row.first;
    // The next move starts at the new caret. Crossing a short row
    // therefore changes the target column for the following move.
    unsigned goal = edit_distance(e, row, e->caret);
    int n = (key == 33 || key == 34) ? (int)a.lines : 1;
    if (key == 33 || key == 38)
        n = -n;
    unsigned dest = edit_clamp((long)k + n, 0, map->count - 1);
    return edit_column(e, map->rows[dest], goal);
}
static int edit_scroll_lines(GuestWindow *c, int dx, long dy) {
    EditLine *e = edit_line(c);
    const EditRows *map = edit_map(c, edit_area(c));
    unsigned top = e->top, left = e->hscroll;
    e->top = edit_clamp((long)e->top + dy, 0, map->count - 1);
    if (dx && edit_horizontal(c)) {
        unsigned widest = 0;
        for (unsigned i = 0; i < map->count; i++) {
            EditRow row = map->rows[i];
            unsigned w = edit_distance(e, row, row.end);
            if (w > widest)
                widest = w;
        }
        long step = e->tabs.cell ? (e->tabs.cell + 1) / 2 : 8;
        e->hscroll = edit_clamp((long)left + step * dx, 0, widest);
    }
    if (e->top != top || e->hscroll != left)
        change_control(c);
    return (int)e->top - (int)top;
}
static int edit_tab_stops(EditLine *e, u32 count, u64 ptr) {
    if (count > EditTabLimit || (count && !ptr))
        return error(87);
    // Validate all entries first. Keep the old settings on failure and
    // do not retain the application-owned pointer.
    EditTabs t = {.count = count, .cell = e->tabs.cell};
    for (unsigned i = 0; i < count; i++) {
        u32 unit = load(ptr + 4 * i, 4);
        if (!unit || unit > 16383)
            return error(87);
        t.stops[i] = (unit * DialogBaseX + 2) / 4;
        if (i && t.stops[i] <= t.stops[i - 1])
            return error(87);
    }
    e->tabs = t;
    e->revision++;
    return 1;
}
typedef struct {
    int x, y;
} EditPosition;
static EditPosition edit_position_in_rows(GuestWindow *c, EditArea a, const EditRows *map,
                                          unsigned at) {
    EditLine *e = edit_line(c);
    unsigned k = edit_row_number(map, at);
    EditRow row = map->rows[k];
    int x = a.x + edit_alignment(c, a, row) + (int)edit_distance(e, row, at) - (int)e->hscroll;
    return (EditPosition){x, a.y + ((int)k - (int)e->top) * control_scale(c).height};
}
static u64 edit_multi(GuestWindow *c, u32 m, u32 w, u64 l) {
    EditLine *e = edit_line(c);
    const EditVersion *v = edit_version(e);
    EditArea a = edit_area(c);
    const EditRows *map = edit_map(c, a);
    switch (m) {
    case EmGetLineCount:
        return map->count;
    case EmLineIndex:
        if (w == ~0u)
            w = edit_row_number(map, e->caret);
        return w < map->count ? map->rows[w].first : ~0ul;
    case EmLineFromChar:
        return edit_row_number(map, w == ~0u ? e->first : w);
    case EmLineLength: {
        if (w == ~0u)
            return edit_unselected(map, e->first, e->last);
        EditRow row = map->rows[edit_row_number(map, w)];
        return row.end - row.first;
    }
    case EmGetLine: {
        if (w >= map->count)
            return 0;
        EditRow row = map->rows[w];
        unsigned n = edit_min(load(l, 2), row.end - row.first);
        if (n)
            memcpy(access_at(l, 2 * n, W), v->value + row.first, 2 * n);
        return n;
    }
    case EmGetRect: {
        u8 *r = access_at(l, 16, W);
        encode(r, 4, a.x);
        encode(r + 4, 4, a.y);
        encode(r + 8, 4, a.right);
        encode(r + 12, 4, a.bottom);
        return 1;
    }
    case EmSetRect:
    case EmSetRectNP:
        for (unsigned i = 0; i < 4; ++i)
            e->area[i] = l ? (int)load(l + 4 * i, 4) : 0;
        e->custom = !!l;
        e->rect_left = e->left;
        e->rect_right = e->right;
        e->margin_wrap = 0;
        if (m == EmSetRect)
            change_control(c);
        else
            sync_edit_caret(c, 0);
        return 0;
    case EmFirstVisible:
        return e->top;
    case EmLineScroll:
        edit_scroll_lines(c, (int)w, (int)l);
        return 1;
    case EmScrollCaret:
        edit_follow(c);
        change_control(c);
        return 1;
    case EmScroll: {
        if (w > 3)
            return 0;
        int step = w & 2 ? a.lines : 1;
        return pair16(edit_scroll_lines(c, 0, (w & 1) ? step : -step), 1);
    }
    case WmWheel:
        edit_scroll_lines(c, 0, -3 * ((short)(w >> 16) / 120));
        return 0;
    case EmCharFromPos: {
        int x = (short)l, y = (short)(l >> 16);
        if (x < 0 || y < 0 || x >= (int)c->box.w || y >= (int)c->box.h)
            return ~0ul;
        unsigned k;
        unsigned position = edit_hit(c, x, y, &k);
        return pair16(position, k);
    }
    case EmPosFromChar: {
        if (w >= v->length)
            return ~0ul;
        EditPosition p = edit_position_in_rows(c, a, map, w);
        return pair16(p.x, p.y);
    }
    default:
        return error(50);
    }
}
