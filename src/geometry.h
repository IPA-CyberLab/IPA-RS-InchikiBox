#pragma once
// Three fixed, bounded client sizes. The selection is immutable after startup.
// Rows in memory and on the wire have no padding, including in compact mode.
#define CompactHeader "P6\n320 96\n255\n"
#define WideHeader "P6\n1024 384\n255\n"
#define TallHeader "P6\n1024 720\n255\n"
enum {
    Tiles = 2, // physical frame width is independent of the window count
    ChildLimit = 32,
    IconPixels96 = 32, // SM_CXICON / SM_CYICON at this process's logical DPI
    DialogBaseX = 8,
    DialogBaseY = 16,
    SmallWidth = 160,
    SmallHeight = 96,
    MaxWidth = 512,
    MaxHeight = 384,  // fixed panes, web and legacy floating windows
    TallHeight = 720, // opt-in floating workspace only
    CompactFrame = sizeof CompactHeader - 1 + 2 * SmallWidth * SmallHeight * 3,
    LargeFrame = sizeof WideHeader - 1 + 2 * MaxWidth * MaxHeight * 3,
    TallFrame = sizeof TallHeader - 1 + 2 * MaxWidth * TallHeight * 3
};
static int wide_screen, tall_screen;
#define FrameVersion (tall_screen ? 3 : wide_screen ? 2 : 1)
#define Width (wide_screen ? MaxWidth : SmallWidth)
#define Height (tall_screen ? TallHeight : wide_screen ? MaxHeight : SmallHeight)
#define FrameSize ((unsigned)(tall_screen ? TallFrame : wide_screen ? LargeFrame : CompactFrame))
#define PpmHeader ((unsigned)(wide_screen ? sizeof WideHeader - 1 : sizeof CompactHeader - 1))
_Static_assert(sizeof WideHeader == sizeof TallHeader, "same size desktop headers");
#define RgbLength (FrameSize - PpmHeader)
#define PixelCount (RgbLength / 3)
static inline const char *ppm_header(void) {
    return tall_screen ? TallHeader : wide_screen ? WideHeader : CompactHeader;
}
