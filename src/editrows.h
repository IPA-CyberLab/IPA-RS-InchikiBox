// Offsets refer to the unchanged UTF-16 text, including any CRLFs.
// A trailing hard break has an empty final line. Even the narrowest
// wrap width advances over at least one complete cluster.
typedef struct {
    u16 first, end;
} EditRow;
typedef struct {
    unsigned count;
    EditRow rows[EditCapacity + 1];
} EditRows;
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
            if (!advance) {
                i++;
                continue;
            }
            unsigned next = edit_next(v, i);
            unsigned step = advance(tabs, v->value + i, next - i, x);
            if (i > first && x + step > wrap) {
                // The delimiter belongs to the preceding visual line.
                if (word > first)
                    i = word;
                break;
            }
            if (v->value[i] == ' ' || v->value[i] == 9)
                word = next;
            x += step;
            i = next;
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
