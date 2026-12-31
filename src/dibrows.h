// GetDIBits and SetDIBits. The guest's packed scan lines have DWORD
// alignment even for a device-dependent source with WORD-aligned rows.
static unsigned dib_pitch(unsigned width, unsigned bits) {
    return ((width * bits + 31) / 32) * 4;
}
static int dib_alias(const Surface *b, u64 address, unsigned bytes) {
    if (!b->dib)
        return 0;
    u64 base = dib_address(b);
    return base < address + bytes && address < base + b->row * b->height;
}
static int dib_attributes(const Surface *b, u64 info) {
    if (dib_alias(b, info, 40))
        return error(87);
    u8 *p = access_at(info, 40, W);
    memset(p, 0, 40);
    encode(p, 4, 40);
    encode(p + 4, 4, b->width);
    encode(p + 8, 4, b->height);
    encode(p + 12, 2, 1);
    encode(p + 14, 2, b->bits);
    encode(p + 20, 4, dib_pitch(b->width, b->bits) * b->height);
    return 1;
}
static unsigned transfer_rows(ContextDC *dc, const u64 *a, int get) {
    Surface *b = surface_by_id(a[1]);
    // SetDIBits ignores hdc for DIB_RGB_COLORS.
    if (!b || (get && !dc))
        return error(InvalidHandle);
    if (uses_bitmap(b, 0))
        return error(170); // ERROR_BUSY
    if (!a[5] || (!get && !a[4]))
        return error(87);
    if ((u32)a[6] || load(a[5], 4) != 40)
        return error(50);
    const u8 *header = access_at(a[5], 40, R);
    unsigned depth = decode(header + 14, 2);
    if (get && !a[4] && !depth)
        return dib_attributes(b, a[5]);
    u32 height = decode(header + 8, 4);
    if (decode(header + 12, 2) != 1 || !height || !decode(header + 4, 4))
        return error(87);
    if ((depth != 24 && depth != 32) || decode(header + 16, 4) || decode(header + 32, 4) ||
        decode(header + 4, 4) != b->width || (height != b->height && height != 0u - b->height) ||
        (!get && b->bits == 1))
        return error(50);
    unsigned pitch = dib_pitch(b->width, depth);
    if (dib_alias(b, a[5], 40))
        return error(87);
    u8 *size = get ? access_at(a[5] + 20, 4, W) : 0;
    if (!a[4]) {
        encode(size, 4, pitch * b->height);
        return 1;
    }
    unsigned start = a[2], count = a[3];
    if (start >= b->height || !count)
        return error(87);
    if (count > b->height - start)
        count = b->height - start;
    if (!raster_cost((u64)b->width * count))
        return error(8);
    unsigned bytes = pitch * count, step = depth / 8;
    u8 *array = access_at(a[4], bytes, get ? W : R);
    if (dib_alias(b, a[4], bytes) || (a[4] < a[5] + 40 && a[5] < a[4] + bytes))
        return error(87);
    // start counts from the bottom even for negative biHeight. Only
    // the order within the clipped band follows the caller's format.
    // bitmap_row resolves the storage direction of the DIB section.
    unsigned top = b->height - start - count;
    for (unsigned j = 0; j < count; ++j) {
        unsigned y = top + (height == b->height ? count - 1 - j : j);
        u8 *p = array + pitch * j;
        if (depth == b->bits) {
            u8 *row = bitmap_row(b, y);
            memcpy(get ? p : row, get ? row : p, b->width * step);
        } else {
            for (unsigned x = 0; x < b->width; ++x) {
                if (get)
                    encode(p + step * x, step, raw_pixel(b, x, y));
                else
                    put_raw(b, x, y, decode(p + step * x, step));
            }
        }
        if (get)
            memset(p + b->width * step, 0, pitch - b->width * step);
    }
    if (get)
        encode(size, 4, pitch * b->height);
    return count;
}
