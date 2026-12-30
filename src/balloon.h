// A single desktop presents at most one notification. Store only bounded
// UTF-16 and a severity per icon. The desktop owns layout and lifetime.
enum {
    BalloonWidth = 370,
    BalloonText = BalloonWidth - 40,
    BalloonLines = 6,
    BalloonChars = BalloonText / 8 + 1, // minimum advance in a validated IBF1
    BalloonLine = 20,
    BalloonTop = 16
};
typedef struct {
    unsigned kind;
    u16 title[TrayTitleUnits], body[TrayInfoUnits];
} TrayNotice;
#pragma clang section bss = "ib_station"
static TrayNotice tray_notes[TraySlots];
static u16 tray_lines[BalloonLines + 1][BalloonChars];
#pragma clang section bss = ""
static unsigned tray_queue[TraySlots], tray_count, tray_rows, tray_dirty;
static u64 tray_deadline;
static int balloon_width(void) {
    return Tiles * Width < BalloonWidth + 2 * TrayGap ? Tiles * Width - 2 * TrayGap : BalloonWidth;
}
static int balloon_left(void) {
    return Tiles * Width - TrayGap - balloon_width();
}
static int balloon_height(void) {
    return 2 * BalloonTop + BalloonLine * tray_rows + (tray_lines[0][0] ? 26 : 0);
}
static int balloon_top(void) {
    return tray_y() - TrayGap - balloon_height();
}
static int balloon_target(void) {
    return tray_deadline &&
           (unsigned)((int)(cursor_position & 65535) - balloon_left()) <
               (unsigned)balloon_width() &&
           (unsigned)((int)(cursor_position >> 16) - balloon_top()) < (unsigned)balloon_height();
}
// Only the active notice needs line breaks. Keep CRLF together, do not
// split a decoded CP932 character, and mark omitted text on the last line.
static const u16 *balloon_line(u16 *dst, const u16 *s, int width, int last) {
    unsigned n = 0;
    while (*s && *s != '\r' && *s != '\n' && n < BalloonChars - 1) {
        int advance = little16(glyph(*s) + 4);
        if (advance > width)
            break;
        width -= advance;
        dst[n++] = *s++;
    }
    if (*s == '\r') {
        ++s;
        if (*s == '\n')
            ++s;
    } else if (*s == '\n')
        ++s;
    if (last && *s) {
        int dots = 3 * little16(glyph('.') + 4);
        while (n && (width < dots || n + 3 >= BalloonChars))
            width += little16(glyph(dst[--n]) + 4);
        if (width >= dots) {
            dst[n++] = '.';
            dst[n++] = '.';
            dst[n++] = '.';
        }
    }
    dst[n] = 0;
    return s;
}
static void balloon_layout(const TrayNotice *note) {
    int width = balloon_width() - 40;
    balloon_line(tray_lines[0], note->title, width - (note->kind ? 28 : 0), 1);
    tray_rows = 0;
    const u16 *s = note->body;
    while (*s && tray_rows < BalloonLines) {
        ++tray_rows;
        s = balloon_line(tray_lines[tray_rows], s, width, tray_rows == BalloonLines);
    }
}
static void balloon_view(u8 *line, int y) {
    int row = y - balloon_top(), h = balloon_height();
    if (row < 0 || row >= h)
        return;
    int left = balloon_left(), width = balloon_width();
    unsigned kind = tray_notes[tray_queue[0] - 1].kind;
    int title = !!tray_lines[0][0];
    if (!title)
        kind = 0;
    static const u32 palette[] = {0x426377, 0x087e79, 0xa6540c, 0xba3047};
    u32 accent = palette[kind];
    int d = row < h / 2 ? row : h - 1 - row;
    int inset = d == 0 ? 5 : d == 1 ? 3 : d == 2 ? 2 : d < 5 ? 1 : 0;
    for (int x = inset; x < width - inset; x++) {
        u32 color = !d || x == inset || x == width - 1 - inset ? 0x99b4c4 : 0xfafcfe;
        if (x < 6)
            color = accent;
        title_pixel(line, left + x, color);
    }
    if (title) {
        int dy = row - BalloonTop;
        if (kind && dy >= -2 && dy < 18) {
            for (int x = -10; x <= 10; x++) {
                int t = dy - 8;
                if (x * x + t * t <= 100)
                    title_pixel(line, left + 28 + x, accent);
            }
            static const u16 marks[][2] = {{0}, {'i', 0}, {'!', 0}, {'X', 0}};
            menu_line_text(line, left + 24, left + 40, dy, marks[kind], 0xffffff);
        }
        menu_line_text(line, left + 20 + (kind ? 28 : 0), left + width - 20, dy, tray_lines[0],
                       accent);
    }
    int body = row - BalloonTop - (title ? 26 : 0);
    if (body >= 0 && (unsigned)(body / BalloonLine) < tray_rows)
        menu_line_text(line, left + 20, left + width - 20, body % BalloonLine,
                       tray_lines[1 + body / BalloonLine], 0x183b50);
}
