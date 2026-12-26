// Only the broker maps this RGB surface. The caller cannot identify an
// owner on the wire. Every coordinate is relative to its own client area.
// Memory transfers are densely packed BGR, independent of DIB padding.
static int raster_packet(unsigned owner, Message *m) {
    unsigned x = m->a, y = m->b, w = m->c & 65535, h = m->c >> 16;
    if (owner >= Clients || m->view > ChildLimit)
        return 0;
    PaintArea *area = display_area(owner, m->view);
    if (m->view && !area->painting)
        return 0;
    unsigned width = m->view ? area->w : client_width(owner);
    unsigned height = m->view ? area->h : client_height(owner);
    if (!w || !h || x >= width || y >= height || w > width - x || h > height - y)
        return 0;
    unsigned sx = m->value >> 32 & 65535, sy = m->value >> 48, op = m->value & 255;
    u32 pat = m->value >> 8 & 0xffffff;
    int within = m->op == BlitWithin, read = m->op == BlitRead;
    if (within) {
        if (m->n || (needs_source(op) &&
                     (sx >= width || sy >= height || w > width - sx || h > height - sy)))
            return 0;
    } else if ((!read && m->op != BlitWrite) || m->n > FileBytes || m->n != w * h * 3 || sx || sy ||
               (read && m->value))
        return 0;
    // Ignore the source clip, like BitBlt. Never read from a peer.
    int from_screen = within && needs_source(op);
    if (m->view && (read || from_screen)) {
        unsigned u = read ? x : sx, v = read ? y : sy;
        if (!within_region(area->visible, u, v) ||
            !within_region(area->visible, u + w - 1, v + h - 1))
            return 0;
    }
    int up = from_screen && y > sy, back = from_screen && y == sy && x > sx;
    for (unsigned line = 0; line < h; line++) {
        unsigned j = up ? h - 1 - line : line;
        for (unsigned col = 0; col < w; col++) {
            unsigned i = back ? w - 1 - col : col;
            if (!read && !visible_pixel(owner, area, x + i, y + j))
                continue;
            u8 *d = area_pixel(owner, area, x + i, y + j);
            if (read) {
                u8 *p = m->data + 3 * (j * w + i);
                p[0] = d[2];
                p[1] = d[1];
                p[2] = d[0];
                continue;
            }
            u32 s = 0;
            if (from_screen) {
                const u8 *p = area_pixel(owner, area, sx + i, sy + j);
                s = (p[0] << 16) | (p[1] << 8) | p[2];
            } else if (!within)
                s = decode(m->data + 3 * (j * w + i), 3);
            u32 old = (d[0] << 16) | (d[1] << 8) | d[2];
            u32 value = apply_rop(op, pat, s, old);
            d[0] = value >> 16;
            d[1] = value >> 8;
            d[2] = value;
        }
    }
    if (!read)
        m->n = 0;
    m->value = w * h;
    return 1;
}
