// A byte advance in CP932 is not necessarily a glyph advance. Decode the
// caller's arrays completely before drawing, including if they alias a DIB.
enum { EtoOpaque = 2, EtoClipped = 4, EtoPdy = 0x2000 };
typedef struct {
    int x, y;
} TextOffset;
static int spaced_cells(TextBlock *b, TextOffset *steps, u64 address, unsigned count, int wide,
                        u64 spacing, int paired) {
    u8 raw[2 * TextUnits];
    u16 offsets[TextUnits + 1];
    unsigned n;
    if (count > (wide ? TextUnits : 2 * TextUnits))
        return error(87);
    if (!text_units(address, count, wide, raw, &n, offsets))
        return 0;
    unsigned stride = paired ? 8 : 4;
    const u8 *dx = spacing && n ? access_at(spacing, count * stride, R) : 0;
    long x = 0, y = 0;
    steps[0] = (TextOffset){0};
    for (unsigned i = 0; i < n;) {
        unsigned used;
        u32 cp = decode_utf16(raw + 2 * i, n - i, &used);
        unsigned width = little16(glyph(cp) + 4);
        if (!dx)
            x += font_advance(b->scale, width);
        else
            for (unsigned j = offsets[i]; j < offsets[i + used]; ++j) {
                x += (int)little32(dx + stride * j);
                if (paired)
                    y -= (int)little32(dx + stride * j + 4);
            }
        if ((int)x != x || (int)y != y)
            return error(534);
        i += used;
        b->cells[b->count++] = (TextCell){cp, offsets[i], width, 0};
        steps[b->count] = (TextOffset){x, y};
    }
    return 1;
}
static u64 extended_text(ContextDC *dc, const u64 *a, int wide) {
    unsigned flags = a[3], count = a[6];
    if (flags & ~(EtoOpaque | EtoClipped | EtoPdy))
        return error(50);
    if (count && !font_data)
        return error(50);
    TextBlock b = {.scale = dc->scale, .flags = flags & EtoClipped ? 0 : DtUnclipped};
    if (flags & (EtoOpaque | EtoClipped)) {
        if (!a[4])
            return error(87);
        const u8 *r = access_at(a[4], 16, R);
        b.left = (int)little32(r);
        b.top = (int)little32(r + 4);
        b.right = (int)little32(r + 8);
        b.bottom = (int)little32(r + 12);
    }
    TextOffset step[TextUnits + 1];
    if (!spaced_cells(&b, step, a[5], count, wide, a[7], flags & EtoPdy))
        return 0;
    TextOrigin origin;
    if (!text_origin(dc, a[1], a[2], step[b.count].x, &origin))
        return 0;
    long next_y = dc->current_y;
    if (dc->alignment & TaUpdate) {
        unsigned align = dc->alignment & TaCenter;
        if (align == TaRight)
            next_y -= (long)step[b.count].y;
        else if (align != TaCenter)
            next_y += step[b.count].y;
        if ((int)next_y != next_y)
            return error(534);
    }
    if ((flags & EtoOpaque) && b.right > b.left && b.bottom > b.top) {
        ColorBrush fill = {.value = dc->background};
        if (!brush_area(dc, b.left, b.top, b.right - b.left, b.bottom - b.top, &fill))
            return 0;
    }
    // Keep natural spans together. An explicit gap changes the next
    // origin, not the shape of the preceding character. Clipping each
    // span never replaces the broker's independent paint region.
    for (unsigned start = 0; start < b.count;) {
        unsigned end = start;
        long width = 0;
        do {
            width += font_advance(b.scale, b.cells[end].width);
            ++end;
        } while (end < b.count && step[end].y == step[start].y &&
                 (long)step[end].x == step[start].x + width);
        if (!line_span(dc, &b, start, end, origin.x + step[start].x, origin.y + step[start].y,
                       width))
            return 0;
        start = end;
    }
    dc->current_x = origin.next;
    dc->current_y = next_y;
    return 1;
}
