// One stop specifies a repeating interval. Several stops are absolute,
// relative to the start of the current visual row.
static unsigned edit_tab(const EditTabs *tabs, unsigned x) {
    if (tabs->count == 1) {
        unsigned every = tabs->stops[0];
        return every - x % every;
    }
    for (unsigned i = 0; i < tabs->count; i++)
        if (tabs->stops[i] > x)
            return tabs->stops[i] - x;
    unsigned base = 32 * DialogBaseX / 4;
    return base - x % base;
}
typedef unsigned (*EditAdvance)(const EditTabs *tabs, const u16 *s, unsigned units, unsigned x);
static unsigned edit_break(const EditVersion *v, unsigned i) {
    if (v->value[i] != 13)
        return 0;
    if (v->value[i + 1] == 10)
        return v->value[i + 2] != 10 ? 2 : 0;
    if (v->value[i + 1] == 13 && v->value[i + 2] == 10)
        return 3;
    return 0;
}
static unsigned edit_build_rows(EditRows *out, const EditVersion *v, unsigned wrap,
                                EditAdvance advance, const EditTabs *tabs, unsigned limit) {
    unsigned first = 0, count = 0;
    for (;;) {
        unsigned i = first, word = first, x = 0, hard = 0, retained = 0;
        while (i < v->length && !(hard = edit_break(v, i))) {
            // A CR LF followed by an extra LF stays in the returned
            // line, including the second LF. It also ends that line.
            if (v->value[i] == 13 && v->value[i + 1] == 10 && v->value[i + 2] == 10) {
                i += 3;
                break;
            }
            if (!advance) {
                i++;
                continue;
            }
            unsigned next = edit_next(v, i);
            unsigned step = advance(tabs, v->value + i, next - i, x);
            u16 ch = v->value[i];
            // Keep adjacent opening brackets together. A sign after
            // digits only separates the runs when repeated.
            if (i > first) {
                u16 previous = v->value[i - 1];
                int opener = ch == '(' || ch == '[';
                int sign = ch == '\\' || ch == '+' || ch == '%';
                if ((opener && previous != '(' && previous != '[') ||
                    (sign && (previous < '0' || previous > '9')) || (ch == '-' && previous != '-'))
                    word = i;
            }
            // A trailing blank or TAB belongs to the preceding row.
            // A TAB that expands past the right edge ends that row.
            int trail = ch == ' ' || ch == 13 || ch == 10 || ch == 9;
            if (i > first && x + step > wrap && !(wrap && trail)) {
                if (word > first)
                    i = word;
                break;
            }
            // A CR at the right edge can absorb the following cluster.
            // EM_GETLINE includes it and EM_FMTLINES leaves it intact.
            if (i > first && x < wrap && x + step >= wrap && next < v->length &&
                ((ch == 13 && v->value[next] > 32) || (ch == 10 && v->value[next] == 10))) {
                i = edit_next(v, next);
                retained = 1;
                break;
            }
            if (trail || ch == '!' || ch == '?' || ch == '|')
                word = next;
            if (ch == '-' && next < v->length && v->value[next] != '-' && v->value[next] != '.') {
                unsigned after = edit_next(v, next);
                unsigned following = advance(tabs, v->value + next, after - next, x + step);
                if (x + step + following <= wrap)
                    word = next;
            }
            x += step;
            i = next;
            if (((ch == 9 && x > wrap) || (ch == 10 && x >= wrap)) && i < v->length &&
                !edit_break(v, i))
                break;
        }
        if (out)
            out->rows[count] = (EditRow){first, i, retained};
        // A lone LF is part of the line, including in EM_GETLINE.
        // At the very end of the text it also creates a final empty row.
        if (++count > limit || (i == v->length && (i == first || v->value[i - 1] != 10)))
            return count;
        first = i + hard;
    }
}
static void edit_rows(EditRows *out, const EditVersion *v, unsigned wrap, EditAdvance advance,
                      const EditTabs *tabs) {
    out->count = edit_build_rows(out, v, wrap, advance, tabs, EditCapacity + 1);
}
static unsigned edit_row_number(const EditRows *lines, unsigned index) {
    unsigned lo = 0, hi = lines->count;
    while (lo + 1 < hi) {
        unsigned mid = (lo + hi) / 2;
        if (lines->rows[mid].first > index)
            hi = mid;
        else
            lo = mid;
    }
    return lo;
}
static unsigned edit_unselected(const EditRows *lines, unsigned first, unsigned last) {
    EditRow a = lines->rows[edit_row_number(lines, first)];
    EditRow b = lines->rows[edit_row_number(lines, last)];
    // Use the raw endpoints: either may be between CR and LF. The
    // signed result can then be negative (returned through a DWORD).
    return first - a.first + b.end - last;
}
// Formatting affects the unchanged prefix and suffix on both sides of
// Undo. Preserve the deleted span at its original numeric position.
static void edit_format_history(EditLine *e) {
    if (!e->history)
        return;
    EditVersion *v = edit_version(e), *prior = e->versions + !e->current;
    unsigned at = v->at;
    if (at > v->length || v->span > v->length - at || prior->at != at || at > prior->length ||
        prior->span > prior->length - at || prior->span > EditCapacity - (v->length - v->span)) {
        edit_forget(e);
        return;
    }
    memcpy(prior->value, v->value, 2 * at);
    memcpy(prior->value + at + prior->span, v->value + at + v->span,
           2 * (v->length - at - v->span + 1));
    prior->length = v->length - v->span + prior->span;
}
// The control exposes the break positions as UTF-16 indices. Materialize
// them once at EM_FMTLINES, so subsequent changes can move or split a
// break. A null map removes complete CR CR LF sequences. Preserve CR LF.
static int edit_format_lines(EditLine *e, const EditRows *map, u16 *work) {
    EditVersion *v = edit_version(e);
    unsigned n = 0;
    if (map) {
        for (unsigned row = 0; row < map->count; row++) {
            EditRow r = map->rows[row];
            unsigned next = row + 1 < map->count ? map->rows[row + 1].first : v->length;
            unsigned span = next - r.first;
            if (span > EditCapacity - n)
                return 0;
            memcpy(work + n, v->value + r.first, 2 * span);
            n += span;
            if (!r.retained && r.end == next && next < v->length && next &&
                v->value[next - 1] != 10) {
                if (EditCapacity - n < 3)
                    return 0;
                work[n++] = 13;
                work[n++] = 13;
                work[n++] = 10;
            }
        }
    } else {
        for (unsigned i = 0; i < v->length;) {
            if (edit_break(v, i) == 3)
                i += 3;
            else
                work[n++] = v->value[i++];
        }
    }
    if (n != v->length) {
        memcpy(v->value, work, n * 2);
        v->value[n] = 0;
        v->length = n;
        e->revision++;
        // The numeric selection survives formatting, including when
        // it lies in a new separator. No edit notification is emitted.
        e->first = edit_min(e->first, n);
        e->last = edit_min(e->last, n);
        e->anchor = edit_min(e->anchor, n);
        e->caret = edit_min(e->caret, n);
        e->origin = edit_min(e->origin, n);
        e->merge = ESet;
        edit_format_history(e);
    }
    return 1;
}
