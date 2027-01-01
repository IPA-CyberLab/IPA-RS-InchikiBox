// Draw only through the current clipped, session-local DC. Colors here
// belong to the runtime, independent of any Windows theme or asset.
static void control_fill(GuestWindow *c, int x, int y, int width, int height, u32 color) {
    if (width < 1 || height < 1)
        return;
    Message m = {.op = Rectangle,
                 .a = x,
                 .b = y,
                 .c = x + width,
                 .value = color | ((u64)(y + height) << 32)};
    record_draw(&c->dc, &m);
}
static void control_box(GuestWindow *c, int x, int y, int width, int height, u32 color) {
    control_fill(c, x, y, width, 1, color);
    control_fill(c, x, y + height - 1, width, 1, color);
    control_fill(c, x, y, 1, height, color);
    control_fill(c, x + width - 1, y, 1, height, color);
}
static void control_label(GuestWindow *c, int x, int y, int align, u32 color) {
    Message m = {.op = PaintText, .b = y, .c = color, .value = 1ul << 32};
    m.n = control_label_bytes(c, m.data);
    if (!m.n)
        return;
    unsigned width;
    FontScale scale = control_scale(c);
    layout_font_string(&m, 0, &width, scale);
    if (custom_scale(scale))
        scale_draw(&m, scale);
    m.a = align == 1   ? ((int)c->box.w - (int)width) / 2
          : align == 2 ? (int)c->box.w - width - x
                       : x;
    record_draw(&c->dc, &m);
}
static void paint_button(GuestWindow *c) {
    int w = c->box.w, h = c->box.h;
    int height = control_scale(c).height;
    unsigned type = button_kind(c), state = c->button_state;
    int down = !!(state & BtnDown), focus = !!(state & BtnFocus);
    u32 color = c->disabled ? 0x968e85 : 0x36291f, edge = c->disabled ? 0xc7bfbc : 0x705f52;
    u32 accent = c->disabled ? 0x989794 : 0x865415;
    control_fill(c, 0, 0, w, h, 0xf9f7f4);
    if (type == BtnFrame) {
        control_box(c, 0, height / 2, w, h - height / 2, edge);
        control_label(c, 8, 0, 0, color);
    } else if (type == BtnPush || type == BtnDefault) {
        control_fill(c, 1, 1, w - 2, h - 2,
                     down                 ? 0xe7caa5
                     : type == BtnDefault ? accent
                                          : 0xffffff);
        control_box(c, 0, 0, w, h, focus ? accent : edge);
        if (focus)
            control_box(c, 2, 2, w - 4, h - 4, down ? accent : 0xe5b97d);
        control_label(c, 0, (h - height) / 2 + down, 1,
                      type == BtnDefault && !down ? 0xffffff : color);
    } else {
        int y = (h - 14) / 2;
        int radio = radio_button(type);
        int marked = state & BtnMask;
        u32 outer = focus || marked ? accent : edge;
        for (int i = 0; i < 14; i++) {
            int row = i < 7 ? i : 13 - i;
            int dx = radio ? (row == 0 ? 4 : row == 1 ? 2 : row < 4 ? 1 : 0) : 0;
            control_fill(c, 4 + dx, y + i, 14 - 2 * dx, 1, outer);
            if (row)
                control_fill(c, 5 + dx, y + i, 12 - 2 * dx, 1, down ? 0xefe1d0 : 0xffffff);
        }
        if (marked == 2)
            control_fill(c, 7, y + 6, 8, 2, accent);
        else if (marked && radio) {
            control_fill(c, 9, y + 4, 4, 6, accent);
            control_fill(c, 8, y + 5, 6, 4, accent);
        } else if (marked) {
            for (int i = 0; i < 8; i++)
                control_fill(c, 6 + i, y + (i < 3 ? 6 + i : 12 - i), 2, 2, accent);
        }
        control_label(c, 24, (h - height) / 2, 0, color);
        if (focus)
            control_box(c, 0, 0, w, h, accent);
    }
}
static void paint_static(GuestWindow *c) {
    int w = c->box.w, h = c->box.h;
    int height = control_scale(c).height;
    unsigned style = c->style & 31;
    if (style >= 4 && style <= 9) {
        static const u32 colors[3] = {0x000000, 0x808080, 0xffffff};
        u32 color = colors[(style - 4) % 3];
        if (style < 7)
            control_fill(c, 0, 0, w, h, color);
        else
            control_box(c, 0, 0, w, h, color);
        return;
    }
    control_fill(c, 0, 0, w, h, 0xf9f7f4);
    control_label(c, 0, c->style & 0x200 ? (h - height) / 2 : 0, style,
                  c->disabled ? 0x968e85 : 0x36291f);
}
#include "editview.h"
#include "listview.h"
#include "comboview.h"
static u64 control_paint(GuestWindow *c) {
    if (!c->update || start_paint(c, 0) < 0)
        return 0;
    if (c->klass->kind == ButtonClass)
        paint_button(c);
    else if (c->klass->kind == EditClass)
        paint_edit(c);
    else if (c->klass->kind == ComboClass)
        paint_combo(c);
    else if (c->klass->kind == ListClass)
        paint_list(c);
    else
        paint_static(c);
    close_dc(c, 1);
    return 0;
}
