#pragma once
// A process-local, immutable light palette in Win32 COLORREF byte order.
// USER accepts a one-based color index in WNDCLASS and FillRect only.
// GDI accepts only brush handles, never these small integer aliases.
typedef struct {
    u64 id;
    u32 value, hollow;
} ColorBrush;
enum { PaletteBase = 0x13800200 };
#define SYSTEM_PAINT(i, bgr) [i] = {PaletteBase + i, bgr, 0}
static const ColorBrush palette[] = {
    SYSTEM_PAINT(0, 0xc8c8c8),  SYSTEM_PAINT(1, 0x493021),  SYSTEM_PAINT(2, 0xe9d1b9),
    SYSTEM_PAINT(3, 0xe6e1dc),  SYSTEM_PAINT(4, 0xf0f0f0),  SYSTEM_PAINT(5, 0xffffff),
    SYSTEM_PAINT(6, 0x646464),  SYSTEM_PAINT(7, 0),         SYSTEM_PAINT(8, 0),
    SYSTEM_PAINT(9, 0),         SYSTEM_PAINT(10, 0xb4b4b4), SYSTEM_PAINT(11, 0xfcf7f4),
    SYSTEM_PAINT(12, 0xababab), SYSTEM_PAINT(13, 0xd77800), SYSTEM_PAINT(14, 0xffffff),
    SYSTEM_PAINT(15, 0xf0f0f0), SYSTEM_PAINT(16, 0xa0a0a0), SYSTEM_PAINT(17, 0x6d6d6d),
    SYSTEM_PAINT(18, 0),        SYSTEM_PAINT(19, 0x434e54), SYSTEM_PAINT(20, 0xffffff),
    SYSTEM_PAINT(21, 0x696969), SYSTEM_PAINT(22, 0xe3e3e3), SYSTEM_PAINT(23, 0),
    SYSTEM_PAINT(24, 0xe1ffff), SYSTEM_PAINT(25, 0),        SYSTEM_PAINT(26, 0xcc6600),
    SYSTEM_PAINT(27, 0xf5dfc8), SYSTEM_PAINT(28, 0xf2ede8), SYSTEM_PAINT(29, 0xd77800),
    SYSTEM_PAINT(30, 0xf0f0f0),
};
#undef SYSTEM_PAINT
static const ColorBrush *system_paint(u64 index) {
    return index < sizeof palette / sizeof *palette && palette[index].id ? palette + index : 0;
}
