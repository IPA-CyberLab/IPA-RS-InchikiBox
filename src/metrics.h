// Metrics for a single virtual monitor, a 96-DPI unaware process and
// explicit-DPI queries. Do not expose Linux display or window settings.
static int metrics_ready;
static unsigned caption_dpi;
static void start_metrics(void) {
    if (!metrics_ready) {
        metrics_ready = 1;
        last_error = 0;
    }
}
// Equal font heights share one pair of metrics. Record widths and menu
// check heights, never system glyphs. The 9-point reference face rounds
// to whole pixels before measuring, independently of the sizing edge.
typedef struct {
    u8 advance, check;
} ThemeGlyph;
static ThemeGlyph theme_glyph(unsigned dpi) {
    static const ThemeGlyph glyphs[] = {
        {4, 7},   {5, 9},   {6, 11},  {6, 11},  {7, 11},  {7, 13},  {8, 15},  {8, 17},  {9, 19},
        {9, 19},  {10, 21}, {10, 23}, {11, 25}, {12, 25}, {12, 27}, {13, 29}, {13, 29}, {14, 31},
        {14, 31}, {15, 35}, {15, 35}, {16, 37}, {16, 37}, {17, 39}, {18, 41}, {18, 41}, {19, 45},
        {19, 45}, {20, 45}, {20, 47}, {21, 47}, {22, 49}, {22, 51}, {23, 51}, {23, 53}, {24, 55},
        {24, 57}, {25, 59}, {25, 59}, {26, 61}, {26, 61}, {27, 61}, {28, 65}};
    unsigned height = metric_px(12, dpi);
    if (height < 6 || height - 6 >= sizeof glyphs / sizeof glyphs[0])
        fail("unsupported nonclient font height", height);
    return glyphs[height - 6];
}
static u64 system_metric(int index, unsigned dpi) {
    if (!dpi)
        return error(87);
    if (dpi > 65535)
        return error(50);
    start_metrics();
    switch (index) {
    case 0:
    case 78:
        return ScreenWidth;
    case 1:
    case 79:
        return ScreenHeight;
    case 2:
    case 3:
    case 9:
    case 10:
    case 20:
    case 21:
        return metric_px(17, dpi);
    case 4:
    case 51:
        return title_height(dpi);
    case 5:
    case 6:
        return 1;
    case 7:
    case 8:
        return 3;
    case 11:
    case 12:
        return metric_px(IconPixels96, dpi);
    case 13:
    case 14:
        // Choose the largest supported cursor at or below the requested
        // scale, falling back to the normal size at low DPI.
        if (dpi > 387)
            fail("unsupported cursor DPI", dpi);
        return dpi >= 384 ? 128 : dpi >= 288 ? 96 : dpi >= 192 ? 64 : dpi >= 144 ? 48 : 32;
    case 15:
        return menu_height(dpi);
    case 28:
    case 34:
        return 4 * (title_height(dpi) - 1 + theme_glyph(dpi).advance) + 2 * border_pixels(dpi);
    case 29:
    case 35:
        return title_height(dpi) + 2 * border_pixels(dpi);
    case 30:
        if (caption_dpi != dpi) {
            caption_dpi = dpi;
            last_error = 0;
        }
        return ((title_height(dpi) - 1) * 28 + 8) / 17;
    case 31:
    case 52:
    case 53:
        return title_height(dpi) - 1;
    case 32:
    case 33:
        return size_pixels(dpi);
    case 47:
    case 57:
        return IconWidth;
    case 48:
    case 58:
        return IconHeight;
    case 49:
    case 50:
        return metric_px(IconPixels96, dpi) / 2;
    case 54:
        return metric_px(19, dpi);
    case 55:
        return menu_height(dpi) - 1;
    case 59:
        return ScreenWidth + TrackMargin;
    case 60:
        return ScreenHeight + TrackMargin;
    case 61:
        return WorkWidth + 2 * TotalFrame;
    case 62:
        return WorkHeight + 2 * TotalFrame;
    case 71:
    case 72:
        return theme_glyph(dpi).check;
    case 76:
    case 77:
        return 0;
    case 80:
    case 81:
        return 1;
    case 92:
        return metric_px(PaddedBorder, dpi);
    case 0x1000: // SM_REMOTESESSION describes the session, not the current connection.
        return process_session && seat_events;
    default:
        fail("unsupported system metric", (u32)index);
    }
}
static int adjust_window_rect(unsigned id, const u64 *a) {
    unsigned dpi = id == ApiAdjustWindowRectExForDpi ? (u32)a[4] : LogicalDpi;
    if (!dpi || !a[0])
        return error(87);
    if (dpi > 65535)
        return error(50);
    start_metrics();
    FrameStyle style = {(u32)a[1], id == ApiAdjustWindowRect ? 0 : (u32)a[3], 0};
    Insets pad = scaled_insets(style, dpi);
    unsigned top = pad.edge + pad.caption + ((u32)a[2] ? menu_height(dpi) : 0);
    u8 *p = access_at(a[0], 16, R | W);
    // RECT contains four signed LONGs. Subtraction can wrap at 32 bits.
    encode(p, 4, (u32)decode(p, 4) - pad.edge);
    encode(p + 4, 4, (u32)decode(p + 4, 4) - top);
    encode(p + 8, 4, (u32)decode(p + 8, 4) + pad.edge);
    encode(p + 12, 4, (u32)decode(p + 12, 4) + pad.edge);
    return 1;
}
