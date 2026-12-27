#pragma once
// Two fixed, bounded client sizes. The selection is immutable after startup.
// Rows in memory and on the wire have no padding, including in compact mode.
#define CompactHeader "P6\n320 96\n255\n"
#define WideHeader "P6\n1024 384\n255\n"
enum {
    Tiles = 2, // physical frame width is independent of the window count
    ChildLimit = 32,
    SmallWidth = 160,
    SmallHeight = 96,
    MaxWidth = 512,
    MaxHeight = 384,
    CompactFrame = sizeof CompactHeader - 1 + 2 * SmallWidth * SmallHeight * 3,
    LargeFrame = sizeof WideHeader - 1 + 2 * MaxWidth * MaxHeight * 3
};
static int wide_screen;
#define Width (wide_screen ? MaxWidth : SmallWidth)
#define Height (wide_screen ? MaxHeight : SmallHeight)
#define FrameSize ((unsigned)(wide_screen ? LargeFrame : CompactFrame))
#define PpmHeader ((unsigned)(wide_screen ? sizeof WideHeader - 1 : sizeof CompactHeader - 1))
#define RgbLength (FrameSize - PpmHeader)
#define PixelCount (RgbLength / 3)
static inline const char *ppm_header(void) {
    return wide_screen ? WideHeader : CompactHeader;
}
