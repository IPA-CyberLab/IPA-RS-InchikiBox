// Only the broker owns the desktop. Published client images stay in
// independent slots even if their screen rectangles overlap completely.
static u8 *wallpaper, *workspace_pixels;
static unsigned presented[Clients];
static unsigned keyboard_owner; // one-based, unlike the always-defined Z order
// Finish a button transition or a complete shortcut before hit-testing
// the next record. WM_LBUTTONDOWN can change capture and a new foreground
// window can interrupt a partially delivered chord. Each wait is bounded
// and the broker keeps servicing both workers, including clipboard RPCs.
static struct {
    u64 until;
    unsigned owner, index, delivered, press;
} input_wait;
static int defer_input(u64 *limit) {
    if (!input_wait.owner)
        return 0;
    if (monotonic() >= input_wait.until) {
        input_wait.owner = 0;
        return 0;
    }
    if (input_wait.until < *limit)
        *limit = input_wait.until;
    return 1;
}
static void input_done(unsigned slot) {
    if (input_wait.owner == slot + 1 && input_wait.delivered)
        input_wait.owner = 0;
}
static unsigned foreground(void) {
    if (keyboard_owner && popup_shown[keyboard_owner - 1] && !popup_disabled[keyboard_owner - 1])
        return keyboard_owner - 1;
    for (unsigned j = 0; j < Clients; j++) {
        unsigned i = popup_top ^ j;
        if (popup_shown[i] && !popup_disabled[i])
            return i;
    }
    return Clients;
}
static void workspace_setup(void) {
    if (!wide_screen)
        fail("workspace display size", Width);
    wallpaper = reserve(RgbLength * 2);
    workspace_pixels = wallpaper + RgbLength;
    // Original blue-green sky and distant ridges, generated once per session.
    for (int y = 0; y < Height; y++)
        for (int x = 0; x < Clients * Width; x++) {
            int rise = Height - y, light = (2 * Width - x) * 40 / (2 * Width);
            int r = 20 + rise * 59 / Height + light, g = 47 + rise * 88 / Height + light,
                b = 69 + rise * 93 / Height + light;
            int dx = x - 896, dy = y - 54;
            if (dx * dx + dy * dy <= 31 * 31) {
                r = 252;
                g = 211;
                b = 156;
            }
            for (int layer = 0; layer < 3; layer++) {
                int u = (x + 71 * layer) % (360 - 44 * layer);
                if (u > 180 - 22 * layer)
                    u = 360 - 44 * layer - u;
                int v = (x + 39 * layer) % 660;
                if (v > 330)
                    v = 660 - v;
                if (y > 78 + 75 * layer + u / 2 + v / 4) {
                    r = 48 - 11 * layer + rise / 24;
                    g = 103 - 22 * layer + rise / 16;
                    b = 132 - 26 * layer + rise / 12;
                }
            }
            u8 *p = pixel_at(wallpaper, x, y);
            p[0] = r;
            p[1] = g;
            p[2] = b;
        }
}
static void overlay(u8 *line, int row, unsigned owner) {
    if (!popup_shown[owner] || !presented[owner])
        return;
    PopupBox box = popup_boxes[owner];
    int x = box.x, y = box.y, r = x + (int)box.w, b = y + (int)box.h;
    int left = x > 0 ? x : 0, right = r < Clients * Width ? r : Clients * Width;
    int top = y > 0 ? y : 0, bottom = b < Height ? b : Height;
    if (left >= right || top >= bottom)
        return;
    // The shadow belongs to the desktop. Never touch a client's pixel data.
    int x0 = x > 10 ? x - 10 : 0, x1 = r + 10 < Clients * Width ? r + 10 : Clients * Width;
    int y0 = y > 6 ? y - 6 : 0, y1 = b + 14 < Height ? b + 14 : Height;
    if (row >= y0 && row < y1) {
        int dy = row < y + 4 ? y + 4 - row : row >= b + 4 ? row - b - 3 : 0;
        for (int col = x0; col < x1; col++) {
            if (row >= top && row < bottom && col == left) {
                col = right - 1;
                continue;
            }
            int dx = col < x ? x - col : col >= r ? col - r + 1 : 0;
            int light = 256 - (11 - dx) * (11 - dy);
            u8 *p = line + col * 3;
            for (int i = 0; i < 3; i++)
                p[i] = (p[i] * light) >> 8;
        }
    }
    if (row >= top && row < bottom)
        memcpy(line + 3 * left, pixel_at(frames->visible, owner * Width + (left - x), row - y),
               3 * (right - left));
}
static unsigned compose_rows(const u8 *dirty) {
    // One scanline of scratch, regardless of the number of changed pixels.
    // In row mode workspace_pixels also serves as the last transmitted image.
    u8 line[RowWidth * 2];
    unsigned size = RowHeader;
    for (int y = 0; y < Height; y++) {
        if (dirty && !dirty[y])
            continue;
        u8 *shown = pixel_at(workspace_pixels, 0, y);
        u8 *p = row_stream ? line : shown;
        memcpy(p, pixel_at(wallpaper, 0, y), RowWidth * 2);
        overlay(p, y, popup_top ^ 1);
        overlay(p, y, popup_top);
        if (row_stream)
            size += append_row(row_packet + size, y, 2 * RowBlocks, shown, p);
    }
    return size;
}
static unsigned compose(void) {
    return compose_rows(0);
}
// First display and all geometry, visibility and Z-order changes use a
// full composition, including shadows and the uncovered wallpaper. A
// content-only change can affect only the translated client scanlines.
static unsigned publish_workspace(unsigned owner) {
    u8 dirty[MaxHeight] = {0};
    PopupBox box = popup_boxes[owner];
    int initial = !presented[owner];
    for (unsigned y = 0; y < MaxHeight; y++) {
        if (!initial && !frames->touched[owner][y])
            continue;
        frames->touched[owner][y] = 0;
        u8 *shown = pixel_at(frames->visible, owner * MaxWidth, y);
        const u8 *drawn = pixel_at(frames->painted, owner * MaxWidth, y);
        unsigned start = 0;
        while (start < RowWidth && same_block(shown + start, drawn + start))
            start += 16;
        if (start == RowWidth)
            continue;
        memcpy(shown + start, drawn + start, RowWidth - start);
        int screen = box.y + (int)y;
        if (popup_shown[owner] && y < box.h && screen >= 0 && screen < MaxHeight)
            dirty[screen] = 1;
    }
    presented[owner] = 1;
    return initial ? compose() : compose_rows(dirty);
}
static void output_workspace(unsigned size) {
    if (row_stream) {
        finish_rows(row_packet, size, ++frame_serial, ScreenRows);
        if (!exact(Write, 1, row_packet, size))
            fail("workspace update", frame_serial);
        return;
    }
    if (!exact(Write, 1, (void *)ppm_header(), PpmHeader) ||
        !exact(Write, 1, workspace_pixels, RgbLength))
        fail("workspace stream", frame_serial);
    frame_serial++;
}
static void send_workspace(void) {
    output_workspace(compose());
}
