// Metrics for a single virtual monitor, a 96-DPI unaware process and
// explicit-DPI queries. Do not expose Linux display or window settings.
static int metrics_ready, caption_ready;
static void start_metrics(void) {
    if (!metrics_ready) {
        metrics_ready = 1;
        last_error = 0;
    }
}
// Non-client text sizes depend on the installed theme and available
// resources. Calibrate the width inside the sizing edges, the menu
// check glyph and the chosen cursor separately from scaled lengths.
typedef struct {
    u16 dpi, text_span, check, cursor;
} ThemeSize;
static ThemeSize theme_at(unsigned dpi) {
    static const ThemeSize sizes[] = {{48, 60, 7, 32},    {72, 92, 11, 32},   {96, 120, 15, 32},
                                      {110, 136, 19, 32}, {120, 148, 19, 32}, {144, 176, 25, 48},
                                      {168, 208, 29, 48}, {192, 232, 31, 64}, {240, 292, 41, 64},
                                      {288, 348, 47, 96}, {384, 464, 65, 128}};
    for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; ++i)
        if (sizes[i].dpi == dpi)
            return sizes[i];
    fail("unsupported theme metric DPI", dpi);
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
        return metric_px(32, dpi);
    case 13:
    case 14:
        return theme_at(dpi).cursor;
    case 15:
        return menu_height(dpi);
    case 28:
    case 34:
        return theme_at(dpi).text_span + 2 * border_pixels(dpi);
    case 29:
    case 35:
        return title_height(dpi) + 2 * border_pixels(dpi);
    case 30:
        if (!caption_ready) {
            caption_ready = 1;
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
        return metric_px(16, dpi);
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
        return theme_at(dpi).check;
    case 76:
    case 77:
        return 0;
    case 80:
    case 81:
        return 1;
    case 92:
        return metric_px(PaddedBorder, dpi);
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
    FrameStyle style = {(u32)a[1], id == ApiAdjustWindowRect ? 0 : (u32)a[3]};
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
