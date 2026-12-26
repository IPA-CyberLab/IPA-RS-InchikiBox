// Compute visual lines from measured glyph widths. A soft line break has
// no representation in the file. The caret follows the next visual line.
typedef struct {
    U start, end;
} Line;
static Line lines[MaxChars + 1];
static U lines_used, scroll, current;
#ifdef SHORTCUTS
static int free_scroll;
#endif
static int offsets[MaxChars + 1];
static W composition[128];
static U composing;
static int x_at(U row, U i) {
    return offsets[i] - offsets[lines[row].start];
}
static int advance(H dc, W c) {
    static W recent[256];
    static int widths[256];
    unsigned index = c & 255;
    if (recent[index] != c) {
        Size extent;
        CHECK(GetTextExtentPoint32W(dc, &c, 1, &extent) && extent.x >= 0 && extent.x <= 256, 14);
        recent[index] = c;
        widths[index] = extent.x;
    }
    return widths[index];
}
static void layout(H dc) {
    U row = 0;
    offsets[0] = 0;
    lines[0].start = 0;
    for (U i = 0; i < book.count; i++) {
        W c = book.text[i];
        int step = c == 10 ? 0 : advance(dc, c);
        offsets[i + 1] = offsets[i] + step;
        if (c == 10 || (i > lines[row].start && x_at(row, i + 1) > 324)) {
            lines[row].end = i;
            lines[++row].start = i + (c == 10);
        }
    }
    lines[row].end = book.count;
    lines_used = row + 1;
    current = row;
    while (lines[current].start > book.point)
        current--;
#ifdef SHORTCUTS
    if (!free_scroll)
#endif
    {
        if (current < scroll)
            scroll = current;
        if (current >= scroll + Rows)
            scroll = current + 1 - Rows;
    }
    if (scroll && scroll + Rows > lines_used)
        scroll = lines_used > Rows ? lines_used - Rows : 0;
}
static U position(U row, int x) {
    if (row >= lines_used)
        return book.count;
    for (U i = lines[row].start; i < lines[row].end; i++)
        if (2 * x < x_at(row, i) + x_at(row, i + 1))
            return i;
    return lines[row].end;
}
static void move(U key) {
    U p = book.point;
    if (key == 0x25)
        p = first() != last() ? first() : p ? p - 1 : 0;
    else if (key == 0x27)
        p = first() != last() ? last() : minimum(p + 1, book.count);
    else if (key == 0x24)
        p = lines[current].start;
    else if (key == 0x23)
        p = lines[current].end;
    else {
        U step = key == 0x21 || key == 0x22 ? Rows : 1;
        U row = key == 0x26 || key == 0x21 ? maximum(current, step) - step
                                           : minimum(current + step, lines_used - 1);
        p = position(row, x_at(current, p));
    }
    book.anchor = book.point = p;
    status = 0;
}
