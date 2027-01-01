#include "logfont.h"
static u64 create_font(const u64 *a, int indirect, int wide) {
    LogicalFont font;
    if (!parse_font(&font, a, indirect, wide))
        return 0;
    for (unsigned i = 0; i < FontSlots; i++)
        if (!logical_fonts[i].id) {
            font.id = gdi_id(ObjFont);
            logical_fonts[i] = font;
            return font.id;
        }
    return error(8);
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
    // Both queries include the terminator. On copy the ANSI call counts
    // only the bytes preceding it, including when the only byte is NUL.
    return wide ? n : n - 1;
}
