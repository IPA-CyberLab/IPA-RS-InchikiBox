// A control uses the same font metrics for paint, pointer placement,
// selection and scrolling. Snapshot complete runs before sending them.
typedef struct {
    u16 pair[2];
    unsigned count, width;
} EditGlyph;
static EditGlyph edit_glyph(const u16 *s, unsigned n, unsigned mask, int proportional) {
    if (!font_data || !n)
        fail("EDIT needs --font IB16.ibf", n);
    unsigned cp = s[0];
    EditGlyph g = {{s[0], 0}, 1, 0};
    if (edit_lead(cp) && n > 1 && edit_trail(s[1])) {
        g.pair[1] = s[1];
        g.count = 2;
        cp = 0x10000 + (cp - 0xd800) * 1024 + s[1] - 0xdc00;
    } else if (edit_lead(cp) || edit_trail(cp))
        cp = g.pair[0] = 0xfffd;
    else if (cp < 32)
        cp = g.pair[0] = ' ';
    if (mask) {
        cp = g.pair[0] = mask;
        if (edit_lead(mask) || edit_trail(mask))
            cp = g.pair[0] = '*';
    }
    const u8 *p = glyph(cp);
    g.width = proportional ? edit_pitch(p) : little16(p + 4);
    return g;
}
// Use the same cell advance as PaintText for a selected HFONT. An EDIT
// without an explicit font keeps the original proportional edit pitch.
static EditGlyph edit_cell(const u16 *s, unsigned n, unsigned mask, unsigned cell) {
    EditGlyph g = edit_glyph(s, n, mask, !cell);
    if (cell)
        g.width = font_advance((FontScale){.width = cell}, g.width);
    return g;
}
static unsigned edit_width(unsigned cell, const u16 *s, unsigned length, unsigned mask,
                           unsigned stop) {
    unsigned width = 0;
    for (unsigned i = 0; i < length && width < stop;) {
        EditGlyph g = edit_cell(s + i, length - i, mask, cell);
        width += g.width;
        i += g.count;
    }
    return width;
}
static unsigned edit_advance(const EditTabs *tabs, const u16 *s, unsigned n, unsigned x) {
    if (*s == 9)
        return edit_tab(tabs, x);
    return edit_width(tabs->cell, s, n, 0, ~0u);
}
static int edit_start_x(GuestWindow *c, EditLine *e) {
    const EditVersion *v = edit_version(e);
    EditArea a = edit_single_area(c);
    if (e->origin || !(c->style & 3))
        return a.x;
    unsigned width = edit_width(e->tabs.cell, v->value, v->length, e->password, a.width);
    if (width >= a.width)
        return a.x;
    return a.x + (a.width - width) / ((c->style & 1) ? 2 : 1);
}
static void edit_reveal(GuestWindow *c) {
    EditLine *e = edit_line(c);
    const EditVersion *v = edit_version(e);
    if (e->origin > e->caret)
        e->origin = e->caret;
    if (c->style & EAutoH) {
        unsigned left = e->caret, span = 1, width = edit_single_area(c).width;
        // Count back from the caret so moving to the end of a long string
        // requires at most one screen of font lookups.
        while (left) {
            unsigned before = edit_previous(v, left);
            span +=
                edit_width(e->tabs.cell, v->value + before, left - before, e->password, c->box.w);
            if (span > width)
                break;
            left = before;
        }
        if (left > e->origin)
            e->origin = left;
    } else
        e->origin = 0;
}
static unsigned edit_at_x(GuestWindow *c, int x) {
    EditLine *e = edit_line(c);
    EditVersion *v = edit_version(e);
    int pos = edit_start_x(c, e);
    if (x < 0 && e->origin)
        return edit_previous(v, e->origin);
    for (unsigned i = e->origin; i < v->length;) {
        unsigned next = edit_next(v, i);
        int width = edit_width(e->tabs.cell, v->value + i, next - i, e->password, c->box.w);
        // With an odd advance the lower integer half is nearer the
        // current character. An exact tie goes to the next one.
        if (x < pos + (width + 1) / 2)
            return i;
        pos += width;
        if (pos >= (int)c->box.w)
            return next;
        i = next;
    }
    return v->length;
}
static EditPosition edit_position_in_line(GuestWindow *c, unsigned at) {
    EditLine *e = edit_line(c);
    const EditVersion *v = edit_version(e);
    int x = edit_start_x(c, e);
    if (at < e->origin)
        x -= (int)edit_width(e->tabs.cell, v->value + at, e->origin - at, e->password, ~0u);
    else
        x += (int)edit_width(e->tabs.cell, v->value + e->origin, at - e->origin, e->password, ~0u);
    return (EditPosition){x, edit_single_area(c).y};
}
static int edit_composing(GuestWindow *c) {
    const ImeState *ic = ime_for_window(c);
    return window.focused == c->hwnd && ic && ic->raw && ime_window(ic) == c->hwnd;
}
// An explicit composition font applies only to the transient text,
// never to the stored document or the surrounding EDIT's font.
static int ime_overlay(const ImeState *ic) {
    return ic->form.style || ic->font.scale.height;
}
static int ime_height(GuestWindow *c, const ImeState *ic) {
    return ic->font.scale.height ? ic->font.scale.height : control_scale(c).height;
}
// Share measurement and masking with the draw. No cleartext from a
// masked field may be copied into the render list, even when resized.
static unsigned scaled_ime(GuestWindow *c, const ImeState *ic, unsigned n, Message *m) {
    _Static_assert((unsigned)KanaLimit <= TextUnits, "one composition per record");
    unsigned mask = edit_line(c)->password, width = 0;
    for (unsigned i = 0; i < n;) {
        EditGlyph g = edit_glyph(ic->composition.text + i, n - i, mask, 0);
        i += g.count;
        width += font_advance(ic->font.scale, g.width);
        if (m) {
            for (unsigned j = 0; j < (mask ? 1u : g.count); j++) {
                encode(m->data + m->n, 2, g.pair[j]);
                m->n += 2;
            }
        }
    }
    return width;
}
static unsigned edit_ime_width(GuestWindow *c, unsigned n) {
    const ImeState *ic = ime_for_window(c);
    if (ic->font.scale.height)
        return scaled_ime(c, ic, n, 0);
    EditLine *e = edit_line(c);
    return c->style & EMulti ? edit_advance(&e->tabs, ic->composition.text, n, 0)
                             : edit_width(e->tabs.cell, ic->composition.text, n, e->password, ~0u);
}
static EditPosition edit_ime_origin(GuestWindow *c) {
    const ImeState *ic = ime_for_window(c);
    const ImeForm *f = &ic->form;
    if (f->style == ImeRect)
        return (EditPosition){f->left, f->top};
    if (f->style == ImeForce)
        return (EditPosition){f->x, f->y};
    int width = edit_ime_width(c, ic->composition.to[ic->composition.count]);
    int w = c->box.w, h = c->box.h;
    return (EditPosition){edit_clamp(f->x, 0, w > width ? w - width : 0),
                          edit_clamp(f->y, 0, h > ime_height(c, ic) ? h - ime_height(c, ic) : 0)};
}
static unsigned edit_ime_cursor(GuestWindow *c) {
    const ImeState *ic = ime_for_window(c);
    const KanaPhrase *p = &ic->composition;
    return p->to[p->converted ? p->target + 1 : p->count];
}
// Derive the queue position with the same font, margins and scroll as
// EM_POSFROMCHAR. The insertion point can also follow the final glyph.
static void sync_edit_caret(GuestWindow *c, int claim) {
    const ImeState *ic = ime_for_window(c);
    if (!claim && (!queue_caret.control || queue_caret.hwnd != c->hwnd))
        return;
    if (!font_data || (desktop && !workspace) || window.focused != c->hwnd || c->owner != running ||
        c->destroying || owner_handoff)
        return;
    EditLine *e = edit_line(c);
    int composing = edit_composing(c);
    unsigned at = composing ? e->first : e->caret;
    EditPosition p;
    if (c->style & EMulti) {
        EditArea a = edit_area(c);
        p = edit_position_in_rows(c, a, edit_map(c, a), at);
    } else {
        edit_reveal(c);
        p = edit_position_in_line(c, at);
    }
    if (composing) {
        if (ic->form.style)
            p = edit_ime_origin(c);
        p.x += edit_ime_width(c, edit_ime_cursor(c));
    }
    QueueCaret next = claim ? (QueueCaret){.hwnd = c->hwnd, .width = 1, .control = 1} : queue_caret;
    int height = composing ? ime_height(c, ic) : control_scale(c).height;
    if (!claim && next.x == p.x && next.y == p.y && next.height == height)
        return;
    next.height = height;
    next.x = p.x;
    next.y = p.y;
    if (!publish_caret(next))
        fail("cannot publish EDIT caret", c->hwnd);
}
static int draw_edit_caret(GuestWindow *c) {
    return (desktop && !workspace) ||
           (queue_caret.control && queue_caret.hwnd == c->hwnd && !queue_caret.hidden);
}
static u64 edit_layout(GuestWindow *c, u32 m, u32 w, u32 l) {
    EditLine *e = edit_line(c);
    const EditVersion *v = edit_version(e);
    if (m == EmGetMargins)
        return pair16(e->left, e->right);
    if (m == EmSetMargins) {
        // Each requested side is independent. EC_USEFONTINFO restores
        // the control's initial margin without changing the other side.
        if (e->multiline && (!e->margin_wrap || e->margin_revision != e->revision ||
                             e->margin_client != c->box.w)) {
            e->margin_wrap = edit_area(c).width + 1;
            e->margin_revision = e->revision;
            e->margin_client = c->box.w;
        }
        unsigned left = (u16)l, right = l >> 16;
        if (left == 0xffff)
            left = 0;
        if (right == 0xffff)
            right = 0;
        if ((w & 1) && left <= c->box.w)
            e->left = left;
        if ((w & 2) && right <= c->box.w)
            e->right = right;
        change_control(c);
        return 0;
    }
    if (m == EmCharFromPos) {
        unsigned x = (u16)l, y = l >> 16;
        if (x >= c->box.w || y >= c->box.h)
            return ~0ul;
        return edit_at_x(c, x);
    }
    if (w >= v->length)
        return ~0ul;
    // In a single line, EM_POSFROMCHAR reports row zero even when
    // the caret itself is inset by the border.
    EditPosition p = edit_position_in_line(c, w);
    return pair16(p.x, 0);
}
static void control_span(GuestWindow *c, Message *m, FontScale scale, int selected, int width) {
    if (selected)
        control_fill(c, (int)m->a, (int)m->b - 1, width, scale.height + 2, 0x854313);
    if (custom_scale(scale))
        scale_draw(m, scale);
    record_draw(&c->dc, m);
}
static int control_text_run(GuestWindow *c, const u16 *s, unsigned n, int x, int y, unsigned color,
                            int selected, unsigned mask, unsigned op, FontScale scale) {
    if (!n || x >= (int)c->box.w)
        return x;
    Message m = {.op = op, .a = x, .b = y, .c = color, .value = 1ul << 32};
    int start = x;
    while (n && x < (int)c->box.w) {
        EditGlyph g = edit_glyph(s, n, mask, op == EditText);
        if (custom_scale(scale))
            g.width = font_advance(scale, g.width);
        s += g.count;
        n -= g.count;
        unsigned chars = mask ? 1 : g.count;
        if (m.n + chars * 2 > TextUnits * 2) {
            // Keep a UTF-16 pair in one message even on a wide display.
            control_span(c, &m, scale, selected, x - start);
            m.op = op;
            m.a = start = x;
            m.n = 0;
        }
        for (unsigned j = 0; j < chars; j++) {
            encode(m.data + m.n, 2, g.pair[j]);
            m.n += 2;
        }
        x += g.width;
    }
    control_span(c, &m, scale, selected, x - start);
    return x;
}
static int control_run(GuestWindow *c, const u16 *s, unsigned n, int x, int y, unsigned color,
                       FontScale scale) {
    return control_text_run(c, s, n, x, y, color, 0, 0, PaintText, scale);
}
static int edit_run(GuestWindow *c, const u16 *s, unsigned n, int x, int y, unsigned color,
                    int selected) {
    return control_text_run(c, s, n, x, y, color, selected, edit_line(c)->password,
                            edit_line(c)->tabs.cell ? PaintText : EditText, control_scale(c));
}
#include "editrowpaint.h"
#include "editime.h"
static void paint_edit(GuestWindow *c) {
    const ImeState *ic = ime_for_window(c);
    EditLine *e = edit_line(c);
    const EditVersion *v = edit_version(e);
    unsigned w = c->box.w, h = c->box.h;
    int focus = window.focused == c->hwnd;
    u32 color = c->disabled ? 0x968e85 : 0x36291f;
    control_fill(c, 0, 0, w, h, c->style & EReadOnly || c->disabled ? 0xeeeae6 : 0xffffff);
    if (c->style & EMulti) {
        paint_edit_rows(c, color, focus);
        paint_edit_ime(c);
        if (c->style & StyleBorder)
            control_box(c, 0, 0, w, h, focus ? 0x865415 : 0x646464);
        return;
    }
    edit_reveal(c);
    int x = edit_start_x(c, e), y = edit_single_area(c).y;
    unsigned first = e->first > e->origin ? e->first : e->origin;
    unsigned last = e->last > e->origin ? e->last : e->origin;
    x = edit_run(c, v->value + e->origin, first - e->origin, x, y, color, 0);
    int caret = x;
    int selected = focus || (c->style & EKeepSelection);
    if (edit_composing(c) && !ime_overlay(ic)) {
        int left = x;
        x = edit_run(c, ic->composition.text, ic->composition.to[ic->composition.count], x, y,
                     0x865415, 0);
        control_fill(c, left, y + control_scale(c).height, x - left, 1, 0x865415);
        caret = x;
    } else {
        x = edit_run(c, v->value + first, last - first, x, y, selected ? 0xffffff : color,
                     selected);
        if (e->caret != e->first)
            caret = x;
    }
    edit_run(c, v->value + last, v->length - last, x, y, color, 0);
    if (focus && e->first == e->last && draw_edit_caret(c) &&
        !(edit_composing(c) && ime_overlay(ic))) {
        int cx = queue_caret.control ? queue_caret.x : caret;
        int cy = queue_caret.control ? queue_caret.y : y;
        if (cx >= 0 && cx < (int)w && cy >= 0 && cy < (int)h)
            control_fill(c, cx, cy, 1, control_scale(c).height, 0x802400);
    }
    paint_edit_ime(c);
    if (c->style & StyleBorder)
        control_box(c, 0, 0, w, h, focus ? 0x865415 : 0x646464);
}
static u64 edit_pointer(GuestWindow *c, u32 m, u64 w, u64 l) {
    EditLine *e = edit_line(c);
    u64 h = c->hwnd;
    if (m == 0x201 || m == 0x203) {
        if (!input_enabled(c))
            return 0;
        focus_api(ApiSetFocus, h);
        if (c->hwnd != h || window.focused != h)
            return 0;
        if (m == 0x203) {
            edit_selection(e, 0, ~0u);
            change_control(c);
            return 0;
        }
        take_pointer(c);
        if (c->hwnd != h || capture_window != h)
            return 0;
        e->dragging = 1;
        edit_move(c, edit_pointer_at(c, l), w & 4);
    } else if (m == 0x215 || m == 0x1f) {
        e->dragging = 0;
        if (m == 0x1f && capture_window == h)
            release_pointer();
    } else if (e->dragging && capture_window == h) {
        edit_move(c, edit_pointer_at(c, l), 1);
        if (m == 0x202) {
            e->dragging = 0;
            release_pointer();
        }
    }
    return 0;
}
