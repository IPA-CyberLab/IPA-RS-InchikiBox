static unsigned icon_serial;

static PrivateIcon *icon_by_id(u64 id) {
    for (unsigned i = 0; id && i < IconSlots; i++)
        if (private_icons[i].id == id)
            return private_icons + i;
    return 0;
}
static unsigned icon_bytes(unsigned count) {
    return count * 4 + (count + 7) / 8;
}
static u8 *icon_image(const PrivateIcon *icon) {
    return pixel_pool + icon->offset;
}
static u8 *icon_plane(const PrivateIcon *icon) {
    return icon_image(icon) + 4 * icon->width * icon->height;
}
static u32 icon_sample(const PrivateIcon *icon, unsigned i) {
    return decode(icon_image(icon) + 4 * i, 4);
}
static PrivateIcon *allocate_icon(unsigned w, unsigned h, unsigned bits) {
    for (unsigned i = 0; icon_serial < 0x100000 && i < IconSlots; i++) {
        PrivateIcon *icon = private_icons + i;
        if (icon->id)
            continue;
        unsigned bytes = (icon_bytes(w * h) + Page - 1) & ~(Page - 1);
        unsigned offset = 0;
        if (!pixel_range(&offset, bytes))
            return 0;
        icon->offset = offset;
        icon->committed = bytes;
        icon->id = 0x13b00000u + icon_serial++;
        icon->width = w;
        icon->height = h;
        icon->bits = bits;
        icon->alpha = icon->mask_only = 0;
        memset(icon_plane(icon), 0, (w * h + 7) / 8);
        return icon;
    }
    return 0;
}
static void icon_store(PrivateIcon *icon, unsigned pos, u32 mask, u32 image) {
    if (mask)
        icon_plane(icon)[pos / 8] |= 1u << (pos % 8);
    encode(icon_image(icon) + 4 * pos, 4, image);
    if (image >> 24)
        icon->alpha = 1;
}
static u32 icon_mask(const PrivateIcon *icon, unsigned pos) {
    return icon_plane(icon)[pos / 8] & (1u << (pos % 8)) ? 0xffffff : 0;
}
// CreateBitmap and CreateIcon take WORD-aligned scan lines, most
// significant pixel first for monochrome. These are not packed DIBs.
static unsigned ddb_stride(unsigned width, unsigned bits) {
    return (width * bits + 15) / 16 * 2;
}
static u64 create_bitmap(const u64 *a) {
    unsigned w = a[0], h = a[1], planes = a[2], bits = a[3];
    if (!w || !h)
        return MonoPixel;
    if (w > 2048 || h > 2048)
        return error(87);
    if (planes != 1 || (bits != 1 && bits != 24 && bits != 32))
        return error(50);
    unsigned bytes = ddb_stride(w, bits) * h;
    if (bytes > PixelBytes || !raster_cost(w * h))
        return error(8);
    const u8 *input = a[4] ? access_at(a[4], bytes, R) : 0;
    Surface *b = allocate_bitmap(w, h, bits, 0, 1);
    if (!b)
        return error(8);
    if (input)
        memcpy(bitmap_row(b, 0), input, bytes);
    return b->id;
}
static u64 create_icon(const u64 *a) {
    unsigned w = a[1], h = a[2], planes = (u8)a[3], bits = (u8)a[4];
    if (!w || !h || !a[5] || !a[6])
        return error(87);
    if (w > IconEdge || h > IconEdge || planes != 1 || (bits != 1 && bits != 24 && bits != 32))
        return error(50);
    if (!raster_cost(w * h))
        return error(8);
    unsigned ms = ddb_stride(w, 1), cs = ddb_stride(w, bits);
    const u8 *mask = access_at(a[5], ms * h, R);
    const u8 *image = access_at(a[6], cs * h, R);
    // A direct 24-bit XOR plane is not a compatible display bitmap on
    // the observed 32-bit desktop. Drawing the mask and exporting the
    // color bitmap have distinct behavior in this case.
    PrivateIcon *icon = allocate_icon(w, h, bits == 24 ? 32 : bits);
    if (!icon)
        return error(8);
    icon->mask_only = bits == 24;
    for (unsigned y = 0; y < h; y++, mask += ms, image += cs)
        for (unsigned x = 0; x < w; x++) {
            unsigned flag = 0x80u >> (x % 8);
            u32 color = bits == 1 ? (image[x / 8] & flag ? 0xffffff : 0)
                                  : decode(image + x * (bits / 8), bits / 8);
            icon_store(icon, y * w + x, mask[x / 8] & flag, color);
        }
    return icon->id;
}
static u64 indirect_icon(u64 info) {
    if (!info)
        return error(87);
    const u8 *p = access_at(info, 32, R);
    if (!decode(p, 4))
        return error(50); // cursor
    u64 image = decode(p + 24, 8);
    Surface *mask = surface_by_id(decode(p + 16, 8)), *color = surface_by_id(image);
    if (!mask || (image && !color))
        return error(InvalidHandle);
    if (uses_bitmap(mask, 0) || (color && uses_bitmap(color, 0)))
        return error(87);
    unsigned w = mask->width, h = color ? mask->height : mask->height / 2;
    if (mask->bits != 1 || (!color && mask->height % 2) ||
        (color && (color->width != w || color->height != h)))
        return error(87);
    if (w > IconEdge || h > IconEdge || (color && color->bits == 1))
        return error(50);
    if (!raster_cost(w * h))
        return error(8);
    // A DIB supplies addressable color data. A 24-bit device bitmap
    // instead yields an empty compatible color plane on this display.
    int convertible = color && (color->dib || color->bits == 32);
    PrivateIcon *icon = allocate_icon(w, h, color ? 32 : 1);
    if (!icon)
        return error(8);
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++)
            icon_store(icon, y * w + x, raw_pixel(mask, x, y),
                       !color        ? raw_pixel(mask, x, y + h)
                       : convertible ? raw_pixel(color, x, y)
                                     : 0);
    return icon->id;
}
// Fill the Win64 ICONINFO layout only after both GDI allocations have
// succeeded. A monochrome HICON returns both planes in a single bitmap.
static u64 describe_icon(const PrivateIcon *icon, u64 out) {
    if (!out)
        return error(87);
    u8 *p = access_at(out, 32, W);
    unsigned w = icon->width, h = icon->height;
    if (!raster_cost(w * h))
        return error(8);
    int mono = icon->bits == 1;
    Surface *mask = allocate_bitmap(w, mono ? h * 2 : h, 1, 0, 1);
    if (!mask)
        return error(8);
    Surface *color = mono ? 0 : allocate_bitmap(w, h, icon->bits, 0, 1);
    if (!mono && !color) {
        remove_gdi(mask->id);
        return error(8);
    }
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            unsigned i = y * w + x;
            put_raw(mask, x, y, icon_mask(icon, i));
            put_raw(mono ? mask : color, x, mono ? y + h : y,
                    icon->mask_only ? icon_mask(icon, i) : icon_sample(icon, i));
        }
    encode(p, 4, 1);
    encode(p + 4, 4, w / 2);
    encode(p + 8, 4, h / 2);
    encode(p + 16, 8, mask->id);
    encode(p + 24, 8, mono ? 0 : color->id);
    return 1;
}
static PrivateIcon *duplicate_icon(const PrivateIcon *icon) {
    unsigned count = icon->width * icon->height;
    if (!raster_cost(count))
        return 0;
    PrivateIcon *copy = allocate_icon(icon->width, icon->height, icon->bits);
    if (!copy)
        return 0;
    if (icon->mask_only) {
        // CopyIcon materializes the same compatible color plane exposed
        // by GetIconInfo, even when the original lacks an XOR plane.
        for (unsigned i = 0; i < count; ++i) {
            u32 mask = icon_mask(icon, i);
            icon_store(copy, i, mask, mask);
        }
    } else {
        copy->alpha = icon->alpha;
        memcpy(icon_image(copy), icon_image(icon), icon_bytes(count));
    }
    return copy;
}
static u64 icon_handle(unsigned id, const u64 *a) {
    PrivateIcon *icon = icon_by_id(a[0]);
    if (!icon)
        return error(BadIcon);
    if (id == ApiDestroyIcon) {
        icon->id = 0;
        return 1;
    }
    if (id == ApiGetIconInfo)
        return describe_icon(icon, a[1]);
    PrivateIcon *copy = duplicate_icon(icon);
    return copy ? copy->id : error(8);
}
static u32 icon_pixel(const PrivateIcon *icon, unsigned i, unsigned mode, u32 background) {
    if (mode == 1)
        return icon_mask(icon, i);
    if (icon->mask_only)
        return mode == 2 ? background : background & icon_mask(icon, i);
    u32 src = icon_sample(icon, i);
    if (mode == 2)
        return src;
    if (icon->alpha) {
        // Keep the original color for DI_IMAGE and GetIconInfo. The
        // source-over operation consumes premultiplied channels instead.
        unsigned alpha = src >> 24;
        u32 premultiplied = alpha << 24;
        for (unsigned bit = 0; bit != 24; bit += 8)
            premultiplied |= (((src >> bit & 255) * alpha) / 255) << bit;
        return blend_color(premultiplied, background, 0x01ff0000);
    }
    return (background & icon_mask(icon, i)) ^ src;
}
static u64 draw_icon(ContextDC *dc, const u64 *a, int extended) {
    long x = (int)a[1], y = (int)a[2];
    const PrivateIcon *icon = icon_by_id(a[3]);
    if (!icon)
        return error(BadIcon);
    unsigned flags = extended ? (u32)a[8] : 11;
    unsigned w = extended ? (u32)a[4] : 0, h = extended ? (u32)a[5] : 0;
    if (!(flags & 3) || (flags & ~31u))
        return error(87);
    if (!w)
        w = (flags & 8) ? IconPixels96 : icon->width;
    if (!h)
        h = (flags & 8) ? IconPixels96 : icon->height;
    if (w > 2048 || h > 2048 || (!dc->screen && !dc->bitmap))
        return error(50);
    const ColorBrush *brush = 0;
    if (extended && a[7]) {
        brush = brush_by_id(a[7]);
        if (!brush)
            return error(InvalidHandle);
        if (brush->hollow)
            return error(50);
    }
    RasterBox r;
    if (!raster_clip(dc, &r, x, y, x + w, y + h))
        return 1;
    if (!raster_cost((r.right - r.x) * (r.bottom - r.y)))
        return error(8);
    RasterArea target;
    unsigned offset = 0;
    if (!raster_area(&target, dc, r, &offset, UsePixels))
        return 0;
    for (int dy = r.y; dy < r.bottom; dy++) {
        unsigned row = sample_range(dy - y, h, icon->height, 0, 0).first * icon->width;
        for (int dx = r.x; dx < r.right; dx++) {
            unsigned index = row + sample_range(dx - x, w, icon->width, 0, 0).first;
            u32 bg = brush ? reverse_rgb(brush->value) : read_color(&target, dx, dy);
            write_color(&target, dx, dy, icon_pixel(icon, index, flags & 3, bg));
        }
    }
    return publish_area(&target);
}
