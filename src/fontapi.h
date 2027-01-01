// Win32 LOGFONT is 28 bytes followed by 32 bytes or 32 UTF-16 code units.
// A face name is a mapping request. No path is ever opened from this field.
static int font_name(LogicalFont *f, u64 field, int wide) {
    if (!field)
        return 1;
    unsigned i = 0, pos = 0;
    while (i < FaceCharacters) {
        u32 c = load(field + (i << wide), 1u << wide);
        if (!c)
            return 1;
        if (i == FaceCharacters - 1)
            return error(87);
        if (wide) {
            if (c >= 0xd800 && c <= 0xdfff) {
                if (c >= 0xdc00 || i + 2 >= FaceCharacters)
                    return error(1113);
                f->family[pos++] = c;
                c = load(field + 2 * (i + 1), 2);
                if (c < 0xdc00 || c > 0xdfff)
                    return error(1113);
                i++;
            }
            i++;
        } else {
            u8 pair[2] = {c, 0};
            if ((c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc))
                pair[1] = load(field + i + 1, 1);
            unsigned step;
            c = decode_sjis(pair, 2, &step);
            if (c > 0xffff)
                return error(1113);
            i += step;
        }
        f->family[pos++] = c;
    }
    return error(87);
}
static u64 create_font(const u64 *a, int indirect, int wide) {
    LogicalFont font = {0};
    u64 name;
    if (indirect) {
        if (!a[0])
            return error(87);
        memcpy(font.prefix, access_at(a[0], LogFontPrefix, R), LogFontPrefix);
        name = a[0] + LogFontPrefix;
    } else {
        for (unsigned i = 0; i < 5; i++)
            encode(font.prefix + 4 * i, 4, a[i]);
        for (unsigned i = 5; i < 13; i++)
            font.prefix[20 + i - 5] = a[i];
        name = a[13];
    }
    const u8 *p = font.prefix;
    long height = (int)little32(p), width = (int)little32(p + 4);
    unsigned weight = little32(p + 16);
    if (height < 0)
        height = -height;
    if (!height)
        height = 16;
    // IB16 has no internal leading. Width zero preserves its aspect ratio.
    if (width < 0 || weight > 1000)
        return error(87);
    if (height > FontPixels || width > FontPixels / 2 || little32(p + 8) || little32(p + 12))
        return error(50);
    if (p[23] != 0 && p[23] != 1 && p[23] != 128)
        return error(50);
    // Preferences among several faces with the same name cannot
    // change a single-face mapping. Outline-only modes are unsupported.
    if (p[24] > 6)
        return error(50);
    if (!font_name(&font, name, wide))
        return 0;
    font.scale = (FontScale){width ? width * 2 : height, height,
                             (weight >= 600 ? FontBold : 0) | (p[20] ? FontItalic : 0) |
                                 (p[21] ? FontUnderline : 0) | (p[22] ? FontStrike : 0)};
    for (unsigned i = 0; i < FontSlots; i++)
        if (!logical_fonts[i].id) {
            font.id = gdi_id(ObjFont);
            logical_fonts[i] = font;
            return font.id;
        }
    return error(8);
}
static unsigned describe_font(const LogicalFont *font, int size, u64 out, int wide) {
    unsigned bytes = LogFontPrefix + (FaceCharacters << wide);
    if (!out)
        return bytes;
    if (size < (int)bytes)
        return 0;
    u8 data[LogFontPrefix + 2 * FaceCharacters] = {0};
    memcpy(data, font->prefix, LogFontPrefix);
    u8 *dst = data + LogFontPrefix;
    for (unsigned i = 0, at = 0; i < FaceCharacters && font->family[i]; i++) {
        unsigned c = font->family[i];
        if (wide) {
            encode(dst + 2 * i, 2, c);
        } else {
            u8 pair[2];
            unsigned used = encode_sjis(c, pair);
            if (!used) {
                if (c >= 0xd800 && c < 0xdc00)
                    ++i;
                pair[0] = '?';
                used = 1;
            }
            if (at + used >= FaceCharacters)
                break;
            memcpy(dst + at, pair, used);
            at += used;
        }
    }
    memcpy(access_at(out, bytes, W), data, bytes);
    return bytes;
}
static unsigned current_face(int capacity, u64 out, int wide) {
    if (!font_data)
        return error(50);
    static const char face[] = "IB16";
    if (!out)
        return sizeof face;
    if (capacity <= 0)
        return error(87);
    unsigned n = capacity < (int)sizeof face ? capacity : (int)sizeof face;
    u8 *dst = access_at(out, n << wide, W);
    for (unsigned i = 0; i < n; i++)
        encode(dst + (i << wide), 1u << wide, i + 1 == n ? 0 : face[i]);
    return n;
}
