// A BI_RGB array is borrowed synchronously from the guest. This object
// has no GDI handle and cannot be selected, retained, or passed to RPC.
// The window path still uses the broker-granted clip and update region.
static unsigned paint_dib(unsigned id, ContextDC *dst, const u64 *a) {
    int stretch = id == ApiStretchDIBits;
    if (!a[9] || !a[10])
        return error(87);
    if ((u32)a[11] || (stretch && (u32)a[12] != 0x00cc0020) || load(a[10], 4) != 40)
        return error(50);
    const u8 *header = access_at(a[10], 40, R);
    int width = decode(header + 4, 4), signed_height = decode(header + 8, 4);
    unsigned depth = decode(header + 14, 2);
    if (width <= 0 || width > 2048 || !signed_height || signed_height < -2048 ||
        signed_height > 2048 || decode(header + 12, 2) != 1)
        return error(87);
    if ((depth != 24 && depth != 32) || decode(header + 16, 4) || decode(header + 32, 4))
        return error(50);

    int height = signed_height < 0 ? -signed_height : signed_height;
    long dx = (int)a[1], dy = (int)a[2];
    int w = a[3], h = a[4], sx = a[5], sy = a[6];
    int sw = stretch ? (int)a[7] : w, sh = stretch ? (int)a[8] : h;
    if (!w || !h || !sw || !sh)
        return 0;
    if (sw < 0 || sh < 0 || w < 0 || h < 0)
        return error(50); // Mirrored DIB rectangles are not implemented.
    if (w > 32767 || h > 32767 || sx < 0 || sy < 0 || sw > width - sx || sh > height - sy)
        return error(87);
    // Convert both a crop and an optional input band to top-left pixel
    // coordinates. For SetDIBitsToDevice the input holds only cLines.
    if (signed_height > 0)
        sy = height - sy - sh;
    int count = height;
    if (!stretch) {
        unsigned start = a[7], lines = a[8];
        if (!lines || start >= (unsigned)height || lines > (unsigned)height - start)
            return error(87);
        count = lines;
        int first = signed_height < 0 ? (int)start : height - (int)start - count;
        int begin = sy > first ? sy : first;
        int end = sy + sh < first + count ? sy + sh : first + count;
        if (end <= begin)
            return 0;
        dy += begin - sy;
        sy = begin - first;
        h = sh = end - begin;
    }
    RasterBox visible;
    if (!raster_clip(dst, &visible, dx, dy, dx + w, dy + h))
        return 0;
    unsigned pitch = dib_pitch(width, depth), bytes = pitch * count;
    const u8 *packed = access_at(a[9], bytes, R);
    if (dst->bitmap && dib_alias(dst->bitmap, a[9], bytes))
        return error(87);
    Surface format = {.width = width,
                      .height = count,
                      .row = pitch,
                      .bits = depth,
                      .top_down = signed_height < 0};
    ContextDC from = {.bitmap = &format};
    RasterArea input = {.dc = &from, .bits = &format, .packed = packed};
    u64 args[] = {a[0], dx, dy, w, h, 0, sx, sy, sw, sh, 0x00cc0020};
    return scaled_transfer(id, dst, args, &input) ? sh : 0;
}
