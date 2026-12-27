// Original decorations composited by the broker. Never use a host
// window system or permit a client to paint into a neighbouring plane.
typedef struct {
    const u8 *letters[WindowLabelBytes / 2];
    unsigned count;
} TitleRun;
static TitleRun titles[Clients];
static unsigned close_dimmed[Clients];
static void caption_text(unsigned owner, const u8 *s, unsigned n) {
    TitleRun *run = titles + owner;
    run->count = 0;
    if (!workspace || !has_caption(popup_styles[owner].style) || !n)
        return;
    if (!font_data)
        fail("window caption needs --font IB16.ibf", owner);
    if (n > WindowLabelBytes || n % 2)
        fail("invalid window label", n);
    for (unsigned i = 0; i < n; i += 2) {
        unsigned cp = little16(s + i);
        if (cp >= 0xd800 && cp < 0xdc00 && i + 4 <= n) {
            unsigned low = little16(s + i + 2);
            if (low >= 0xdc00 && low <= 0xdfff) {
                i += 2;
                cp = 0x10000 + ((cp - 0xd800) << 10) + low - 0xdc00;
            }
        }
        run->letters[run->count++] = glyph(cp);
    }
}
static void title_pixel(u8 *line, int x, u32 rgb) {
    u8 *p = line + 3 * x;
    p[0] = rgb >> 16;
    p[1] = rgb >> 8;
    p[2] = rgb;
}
static int title_symbol(int button, int x, int y, int zoom) {
    if (x < -5 || x > 5 || y < -5 || y > 5)
        return 0;
    if (button == HitClose)
        return x == y || x == -y;
    if (button == HitMinimum)
        return y == 2;
    if (!zoom)
        return x == -5 || x == 5 || y == -5 || y == 5;
    return (x >= -2 && y <= 2 && (x == 5 || y == -5)) ||
           (x <= 2 && y >= -2 && (x == -5 || x == 2 || y == -2 || y == 5));
}
static void decorate(u8 *line, int row, unsigned owner, int left, int right) {
    PopupBox box = popup_boxes[owner];
    FrameStyle f = popup_styles[owner];
    int active = keyboard_owner == owner + 1;
    Insets pad = frame_insets(f);
    int edge = pad.edge, y = row - box.y;
    int first = box.x + edge, last = box.x + (int)box.w - edge;
    int title_y = y - edge;
    int on_title = (unsigned)title_y < pad.caption;
    int count = title_count(f), span = title_span(f);
    int zoom = !!(popup_state[owner] & PopupZoomed);
    u32 bar = active ? 0x1e5261 : 0xd9e5eb, text = active ? 0xf9feff : 0x364c59;
    for (int x = left; x < right; x++) {
        int inside = x >= first && x < last;
        if (inside && title_y >= (int)pad.caption && y + edge < (int)box.h) {
            x = last - 1;
            continue;
        }
        int border = x == box.x || x == box.x + (int)box.w - 1 || !y || y + 1 == (int)box.h;
        u32 color = border ? (active ? 0x0f3948 : 0x5f7886) : bar;
        if (on_title && inside) {
            int which = (last - 1 - x) / span;
            if (which < count &&
                (last - 1 - x) % span < span - ((f.extended & ToolWindow) ? 0 : 4)) {
                int dx = x - (last - which * span - span / 2);
                int dy = title_y - (int)pad.caption / 2;
                int button = button_code(which);
                int enabled =
                    button_enabled(f, button) && !(button == HitClose && close_dimmed[owner]);
                if (button == HitClose && active && enabled)
                    color = 0xa94233;
                if (title_symbol(button, dx, dy, zoom))
                    color = enabled ? text : 0x88979f;
            } else if ((f.style & SystemMenu) && !(f.extended & ToolWindow) && x - first < 20) {
                int dx = x - first - 5, dy = title_y - (int)pad.caption / 2;
                if (dx >= 0 && dx < 12 && dy >= -6 && dy < 6)
                    color = dy < -3 ? 0xfab951 : (dx < 4 ? 0x67c8bb : 0xffffff);
            }
        }
        title_pixel(line, x, color);
    }
    int glyph_y = title_y - ((int)pad.caption - 16) / 2;
    if (!on_title || (unsigned)glyph_y >= 16)
        return;
    int x = first + ((f.style & SystemMenu) && !(f.extended & ToolWindow) ? 24 : 7);
    TitleRun *run = titles + owner;
    for (unsigned i = 0; i < run->count; i++) {
        const u8 *g = run->letters[i];
        int advance = little16(g + 4);
        if (x + advance > last - count * span - 4)
            break;
        unsigned bits = little16(g + 6 + 2 * glyph_y);
        for (int j = 0; j < advance; j++)
            if (x + j >= left && x + j < right && (bits & (1u << j)))
                title_pixel(line, x + j, text);
        x += advance;
    }
}
