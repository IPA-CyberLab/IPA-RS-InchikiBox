typedef struct {
    u32 owner, window, id, callback, version;
    unsigned hidden, picture, showtip;
    u16 tip[TrayUnits];
    u8 tile[2][TraySize];
} TrayItem;
#pragma clang section bss = "ib_station"
static TrayItem tray_items[TraySlots];
#pragma clang section bss = ""
static unsigned tray_hot, tray_pressed, tray_buttons;
// The shell owns navigation. It never changes which application will
// receive ordinary keys once the operator leaves the notification area.
static unsigned tray_selected, tray_return;
static int tray_y(void) {
    return Height - TrayGap - TrayCell;
}
// Stable insertion slots. Hidden icons consume no screen space.
static int tray_x(unsigned slot) {
    int x = Tiles * Width - TrayGap - TrayCell;
    for (unsigned i = 0; i < slot; i++)
        if (tray_items[i].window && !tray_items[i].hidden)
            x -= TrayCell;
    return x;
}
static unsigned tray_hit(void) {
    if ((unsigned)((int)(cursor_position >> 16) - tray_y()) >= TrayCell)
        return 0;
    int x = cursor_position & 65535;
    for (unsigned i = 0; i < TraySlots; i++)
        if (tray_items[i].window && !tray_items[i].hidden && (unsigned)(x - tray_x(i)) < TrayCell)
            return i + 1;
    return 0;
}
static void tray_tip(u8 *line, int y) {
    unsigned hit = tray_selected ? tray_selected : tray_hot;
    if (!hit || !font_data || tray_buttons)
        return;
    const TrayItem *item = tray_items + hit - 1;
    if (!item->window || item->hidden || !item->tip[0] || (item->version == 4 && !item->showtip))
        return;
    int row = y - (tray_y() - 32);
    if ((unsigned)row >= 26)
        return;
    int end = tray_x(hit - 1) + TrayCell, width = 16;
    for (unsigned i = 0; item->tip[i] && width < 360; i++)
        width += little16(glyph(item->tip[i]) + 4);
    int left = end - width;
    if (left < TrayGap)
        left = TrayGap;
    for (int x = left; x < end; x++) {
        int rim = row == 0 || row == 25 || x == left || x == end - 1;
        if (!rim || (row && row != 25) || (x > left && x < end - 1))
            title_pixel(line, x, rim ? 0xa3baca : 0xf6fafc);
    }
    menu_line_text(line, left + 8, end - 8, row - 5, item->tip, 0x113045);
}
#include "balloon.h"
static void tray_overlay(u8 *line, int y) {
    int row = y - tray_y();
    if ((unsigned)row >= TrayCell) {
        if (row < 0 && tray_deadline)
            balloon_view(line, y);
        else if (row < 0)
            tray_tip(line, y);
        return;
    }
    for (unsigned i = 0; i < TraySlots; i++) {
        const TrayItem *item = tray_items + i;
        if (!item->window || item->hidden)
            continue;
        int left = tray_x(i), focused = tray_selected == i + 1;
        int hot = tray_selected ? focused : tray_hot == i + 1;
        for (int x = 0; x < TrayCell; x++) {
            u32 ink = hot ? TrayOver : TrayBase;
            if (hot && row >= TrayCell - 2 && x >= 5 && x < TrayCell - 5)
                ink = 0x6fe1d5;
            if (focused && (row == 1 || x == 1 || row == TrayCell - 2 || x == TrayCell - 2) &&
                row >= 1 && x >= 1 && row < TrayCell - 1 && x < TrayCell - 1)
                ink = 0xffdd88;
            title_pixel(line, left + x, ink);
        }
        if (item->picture && (unsigned)(row - TrayPadding) < TrayEdge)
            memcpy(line + 3 * (left + TrayPadding),
                   item->tile[hot] + 3 * TrayEdge * (row - TrayPadding), 3 * TrayEdge);
    }
}
