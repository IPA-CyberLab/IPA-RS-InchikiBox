// The virtual monitor uses logical pixels at 96 DPI. The frame of a
// captioned, resizable window includes both sizing and padded borders.
enum {
    LogicalDpi = 96,
    SizeFrame = 4,
    PaddedBorder = 4,
    TotalFrame = SizeFrame + PaddedBorder,
    TrackMargin = 2 * (TotalFrame + 2)
};
static int metrics_ready;
static u64 system_metric(int index) {
    if (!metrics_ready) {
        metrics_ready = 1;
        last_error = 0;
    }
    switch (index) {
    case 0:
    case 78:
        return ScreenWidth;
    case 1:
    case 79:
        return ScreenHeight;
    case 28:
    case 34:
        return 136;
    case 29:
    case 35:
        return 39;
    case 32:
    case 33:
        return SizeFrame;
    case 47:
    case 57:
        return IconWidth;
    case 48:
    case 58:
        return IconHeight;
    case 59:
        return ScreenWidth + TrackMargin;
    case 60:
        return ScreenHeight + TrackMargin;
    case 61:
        return WorkWidth + 2 * TotalFrame;
    case 62:
        return WorkHeight + 2 * TotalFrame;
    case 76:
    case 77:
        return 0; // primary monitor at the origin
    case 80:
    case 81:
        return 1; // one virtual display, one pixel format
    case 92:
        return PaddedBorder;
    default:
        fail("unsupported system metric", (u32)index);
    }
}
