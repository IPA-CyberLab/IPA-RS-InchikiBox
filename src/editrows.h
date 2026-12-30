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
        unsigned i = first, word = first, x = 0, hard = 0;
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
            // Keep adjacent hyphens together when moving a word across
            // the edge, with a break opportunity at either end of the run.
            if (ch == '-' && i > first && v->value[i - 1] != '-')
                word = i;
            // A trailing blank or TAB belongs to the preceding row.
            // A TAB that expands past the right edge ends that row.
            int trail = ch == ' ' || ch == 13 || ch == 10 || ch == 9;
            if (i > first && x + step > wrap && !(wrap && trail)) {
                if (word > first)
                    i = word;
                break;
            }
            if (trail || (ch == '-' && v->value[next] != '-'))
                word = next;
            x += step;
            i = next;
            if (((ch == 9 && x > wrap) || (ch == 10 && x >= wrap)) && i < v->length &&
                !edit_break(v, i))
                break;
        }
        if (out)
            out->rows[count] = (EditRow){first, i};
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
            if (r.end == next && next < v->length && next && v->value[next - 1] != 10) {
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
        if (e->history && (v->at > n || v->span > n - v->at))
            edit_forget(e);
    }
    return 1;
}
