// CHAR_INFO is four guest bytes. Both endpoints of SMALL_RECT are
// inclusive. Keep offsets signed during clipping, even for negative left
// and top coordinates, then compute byte positions in the caller's stride.
static int screen_short(u16 n) {
    return (int)(n ^ 0x8000) - 0x8000;
}
static ConsoleCell *screen_cell(TextScreen *s, unsigned position) {
    return s->cells + (s->origin + position) % ConsoleCells;
}
static int screen_clip(int *first, int *last, int size, int offset, int count) {
    if (*first < 0)
        *first = 0;
    if (*first + offset < 0)
        *first = -offset;
    if (*last >= size)
        *last = size - 1;
    if (*last + offset >= count)
        *last = count - offset - 1;
    return *first <= *last;
}
// Preserve the requested origin on empty transfers. In particular,
// an invalid array origin and an off-screen read are distinguishable
// even though neither operation transfers a cell.
static u32 empty_screen_rect(u8 *rect, int left, int top, unsigned reason) {
    encode(rect + 4, 2, left - 1);
    encode(rect + 6, 2, top - 1);
    return error(reason);
}
static u32 screen_region(TextScreen *s, const u64 *a, int put) {
    int w = screen_short(a[2]), h = screen_short(a[2] >> 16);
    if (w <= 0 || h <= 0 || !a[1] || !a[4])
        return error(87);
    u8 *rect = access_at(a[4], 8, R | W);
    int left = screen_short(decode(rect, 2)), top = screen_short(decode(rect + 2, 2));
    int right = screen_short(decode(rect + 4, 2)), bottom = screen_short(decode(rect + 6, 2));
    int x = screen_short(a[3]), y = screen_short(a[3] >> 16);
    if (x >= w || y >= h)
        return put ? error(87) : empty_screen_rect(rect, left, top, 1);
    int dx = x - left, dy = y - top;
    int origin_x = left, origin_y = top;
    int ordered = right >= left && bottom >= top;
    if (!screen_clip(&left, &right, ConsoleColumns, dx, w) ||
        !screen_clip(&top, &bottom, ConsoleRows, dy, h)) {
        // A nonnegative destination beyond the right/bottom edge
        // was accepted without changing SMALL_RECT on the reference.
        if (put && (origin_x >= ConsoleColumns || origin_y >= ConsoleRows) && ordered && x >= 0 &&
            y >= 0)
            return 1;
        return empty_screen_rect(rect, origin_x, origin_y, 87);
    }
    // After clipping each buffer index is in [0, 32767 * 32767).
    // Check the whole span before changing the first cell or output rect.
    u64 end = (u64)(bottom + dy) * w + (right + dx) + 1;
    u8 *data = access_at(a[1], end * 4, put ? R : W);
    for (int y = top; y <= bottom; y++) {
        u64 offset = (u64)(y + dy) * w + (left + dx);
        for (int x = left; x <= right; x++, offset++) {
            ConsoleCell *cell = screen_cell(s, y * ConsoleColumns + x);
            u8 *p = data + 4 * offset;
            if (put) {
                cell->ch = decode(p, 2);
                cell->attr = decode(p + 2, 2);
            } else {
                encode(p, 2, cell->ch);
                encode(p + 2, 2, cell->attr);
            }
        }
    }
    encode(rect, 2, left);
    encode(rect + 2, 2, top);
    encode(rect + 4, 2, right);
    encode(rect + 6, 2, bottom);
    return 1;
}
// Writing character codes independently of their color preserves both
// cells' colors and avoids leaving a stale half of an existing wide pair.
static void break_screen_pair(TextScreen *s, unsigned pos) {
    ConsoleCell *cell = screen_cell(s, pos);
    unsigned column = pos % ConsoleColumns;
    if ((cell->attr & ScreenLead) && column + 1 < ConsoleColumns) {
        ConsoleCell *next = screen_cell(s, pos + 1);
        if (next->attr & ScreenTail) {
            next->ch = ' ';
            next->attr &= ~ScreenTail;
        }
    }
    if ((cell->attr & ScreenTail) && column) {
        ConsoleCell *prev = screen_cell(s, pos - 1);
        if (prev->attr & ScreenLead) {
            prev->ch = ' ';
            prev->attr &= ~ScreenLead;
        }
    }
    cell->attr &= ~(ScreenLead | ScreenTail);
}
static u32 screen_linear(TextScreen *s, const u64 *a, unsigned id) {
    int attribute = id == ApiWriteConsoleOutputAttribute || id == ApiFillConsoleOutputAttribute;
    int ansi = id == ApiWriteConsoleOutputCharacterA || id == ApiFillConsoleOutputCharacterA;
    int fill = id == ApiFillConsoleOutputAttribute || id == ApiFillConsoleOutputCharacterW ||
               id == ApiFillConsoleOutputCharacterA;
    int start = screen_position(a[3]);
    u32 n = a[2];
    if (start < 0 || !a[4] || (n && !fill && !a[1]))
        return error(87);
    if (ansi && !fill) {
        if (n > ConversionLimit)
            return error(8);
    } else if (n > ConsoleCells - (unsigned)start)
        n = ConsoleCells - start;
    u8 *result = access_at(a[4], 4, W);
    const u8 *src = fill || !n ? 0 : access_at(a[1], ansi ? n : 2 * n, R);
    unsigned count = 0, consumed = 0, pos = start;
    // Width and unsupported characters must be checked before any
    // partial write. This also snapshots input aliased by the output.
    _Static_assert(sizeof nls_work.bytes >= 2 * ConsoleCells, "screen scratch");
    while (consumed < n && pos < ConsoleCells) {
        unsigned used = 1;
        u32 v;
        if (ansi) {
            u8 byte = a[1];
            v = fill ? screen_decode(&byte, 1, &used)
                     : screen_decode(src + consumed, n - consumed, &used);
            if (v == ~0u)
                return error(1113);
            if (v > 0xffff)
                return error(50);
        } else
            v = fill ? (u16)a[1] : decode(src + 2 * count, 2);
        consumed += used;
        unsigned width = attribute ? 1 : screen_width(v);
        if ((attribute && (v & (ScreenLead | ScreenTail))) || !width ||
            (width == 2 && (fill || pos % ConsoleColumns == ConsoleColumns - 1)))
            return error(50);
        encode(nls_work.bytes + 2 * count, 2, v);
        ++count;
        pos += width;
    }
    pos = start;
    for (unsigned i = 0; i < count; ++i) {
        u16 v = decode(nls_work.bytes + i * 2, 2);
        ConsoleCell *cell = screen_cell(s, pos);
        if (attribute) {
            cell->attr =
                (cell->attr & (ScreenLead | ScreenTail)) | (v & ~(ScreenLead | ScreenTail));
            ++pos;
            continue;
        }
        break_screen_pair(s, pos);
        cell->ch = v;
        ++pos;
        if (screen_width(v) == 2) {
            break_screen_pair(s, pos);
            ConsoleCell *second = screen_cell(s, pos++);
            cell->attr |= ScreenLead;
            second->ch = v;
            second->attr |= ScreenTail;
        }
    }
    encode(result, 4, consumed);
    return 1;
}
// Character reads clip to the caller's span of cells before conversion.
// A visible half is a blank. A complete pair is returned once. Do not
// change the cells or clip an attribute read, even for a single half.
static int screen_char_in_span(ConsoleCell cell, unsigned offset, unsigned span) {
    if (cell.attr & ScreenTail)
        return offset ? -1 : ' ';
    if ((cell.attr & ScreenLead) && offset + 1 == span)
        return ' ';
    return cell.ch;
}
// The requested extent counts screen cells. Convert the whole run
// of non-continuation characters to the selected output code page.
// A short ANSI destination receives zero bytes, not a partial prefix.
static u32 screen_read_bytes(TextScreen *s, const u64 *a) {
    int start = screen_position(a[3]);
    unsigned capacity = a[2];
    if (start < 0 || !a[4] || (capacity && !a[1]))
        return error(87);
    u8 *count = access_at(a[4], 4, W);
    _Static_assert(sizeof nls_work.bytes >= 3 * ConsoleCells, "screen bytes");
    unsigned n = 0;
    unsigned span = ConsoleCells - (unsigned)start;
    if (span > capacity)
        span = capacity;
    for (unsigned i = start; i < start + span; ++i) {
        ConsoleCell cell = *screen_cell(s, i);
        int ch = screen_char_in_span(cell, i - start, span);
        if (ch < 0)
            continue;
        if (ch >= 0xd800 && ch <= 0xdfff)
            return error(50);
        u8 bytes[4];
        unsigned length =
            console_output_page == UTF8 ? encode_utf8(ch, bytes) : encode_sjis(ch, bytes);
        if (!length)
            return error(1113);
        if (length > capacity - n) {
            n = 0;
            break;
        }
        memcpy(nls_work.bytes + n, bytes, length);
        n += length;
    }
    if (span) {
        u8 *dest = access_at(a[1], n > span ? n : span, W);
        memcpy(dest, nls_work.bytes, n);
        if (n < span)
            memset(dest + n, 0, span - n);
    }
    encode(count, 4, n);
    return 1;
}
static u32 screen_cursor(TextScreen *s, u64 data, int set) {
    if (!data)
        return error(87);
    u8 *p = access_at(data, 8, set ? R : W);
    if (set) {
        u32 size = decode(p, 4);
        if (!size || size > 100)
            return error(87);
        s->cursor_size = size;
        s->cursor_visible = !!decode(p + 4, 4);
    } else {
        encode(p, 4, s->cursor_size);
        encode(p + 4, 4, s->cursor_visible);
    }
    return 1;
}
// A scroll can copy between overlapping rows or columns and can also
// move part of its source out of bounds. The clip restricts changes,
// not the coordinates from which a visible destination obtains its data.
typedef struct {
    int left, top, right, bottom;
} ScreenRect;
static ScreenRect screen_rect(u64 addr) {
    u8 *p = access_at(addr, 8, R);
    return (ScreenRect){screen_short(decode(p, 2)), screen_short(decode(p + 2, 2)),
                        screen_short(decode(p + 4, 2)), screen_short(decode(p + 6, 2))};
}
static int in_screen_rect(ScreenRect r, int x, int y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}
static u32 screen_scroll(TextScreen *s, const u64 *a) {
    if (!a[1] || !a[4])
        return error(87);
    ScreenRect r = screen_rect(a[1]);
    ScreenRect clip =
        a[2] ? screen_rect(a[2]) : (ScreenRect){0, 0, ConsoleColumns - 1, ConsoleRows - 1};
    int dx = screen_short(a[3]) - r.left, dy = screen_short(a[3] >> 16) - r.top;
    u8 *p = access_at(a[4], 4, R);
    ConsoleCell fill = {decode(p, 2), decode(p + 2, 2)};
    if (r.right < r.left || r.bottom < r.top)
        return error(87);
    if (!screen_clip(&clip.left, &clip.right, ConsoleColumns, 0, ConsoleColumns) ||
        !screen_clip(&clip.top, &clip.bottom, ConsoleRows, 0, ConsoleRows))
        return 1;
    // Retain the previous contents in the worker's bounded scratch area.
    // Touched cells are selected in logical coordinates, even on wrap.
    _Static_assert(sizeof nls_work.bytes >= sizeof s->cells, "scroll scratch");
    memcpy(nls_work.bytes, s->cells, sizeof s->cells);
    for (int y = clip.top; y <= clip.bottom; ++y) {
        for (int x = clip.left; x <= clip.right; ++x) {
            ConsoleCell *dst = screen_cell(s, y * ConsoleColumns + x);
            int sx = x - dx, sy = y - dy;
            if (sx >= 0 && sy >= 0 && sx < ConsoleColumns && sy < ConsoleRows &&
                in_screen_rect(r, sx, sy)) {
                unsigned index = (s->origin + sy * ConsoleColumns + sx) % ConsoleCells;
                memcpy(dst, nls_work.bytes + index * sizeof *dst, sizeof *dst);
            } else if (in_screen_rect(r, x, y))
                *dst = fill;
        }
    }
    return 1;
}
