// Simple marks built out of client drawing primitives. No system bitmap
// or vector path is loaded from a Windows installation.
static void notice_paint(unsigned symbol, int buttons_height) {
    GuestWindow *w = &window;
    if (!w->update || start_paint(w, 0) < 0)
        return;
    int width = w->box.w, height = w->box.h;
    control_fill(w, 0, 0, width, height, 0xf9f7f4);
    control_fill(w, 0, height - buttons_height, width, 1, 0xddd8d3);
    if (symbol) {
        static const u32 background[] = {0, 0x3e3ec6, 0xa45b3c, 0x0069aa, 0x985c12};
        int x = 22, y = 22;
        control_fill(w, x + 2, y, 24, 28, background[symbol]);
        control_fill(w, x, y + 2, 28, 24, background[symbol]);
        if (symbol == 1) {
            for (int i = 0; i < 13; i++) {
                control_fill(w, x + 7 + i, y + 7 + i, 3, 3, 0xffffff);
                control_fill(w, x + 19 - i, y + 7 + i, 3, 3, 0xffffff);
            }
        } else if (symbol == 2) {
            control_fill(w, x + 9, y + 5, 10, 3, 0xffffff);
            control_fill(w, x + 8, y + 7, 3, 4, 0xffffff);
            control_fill(w, x + 17, y + 7, 3, 6, 0xffffff);
            control_fill(w, x + 13, y + 12, 6, 3, 0xffffff);
            control_fill(w, x + 12, y + 14, 4, 4, 0xffffff);
            control_fill(w, x + 12, y + 20, 4, 4, 0xffffff);
        } else {
            control_fill(w, x + 12, y + (symbol == 3 ? 5 : 11), 4, 12, 0xffffff);
            control_fill(w, x + 12, y + (symbol == 3 ? 19 : 5), 4, 4, 0xffffff);
        }
    }
    close_dc(w, 1);
}
