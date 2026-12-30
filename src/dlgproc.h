// One dialog may occupy the process's one top-level window. A callback
// receives only guest values, including the three pointer-sized DWLP slots.
#include "boxpaint.h"
enum { WmInitDialog = 0x110, WmNextControl = 0x28, SetDefaultID = 0x401 };
enum { DialogBaseX = 8, DialogBaseY = 16 };
static struct {
    u64 hwnd, result;
    u32 default_id;
    int modal, ending;
    u32 choices, cancel, symbol;
    void (*command)(u64 hwnd, u64 wp, u64 lp);
} dialog_state;
static int own_dialog(u64 hwnd) {
    return hwnd && hwnd == window.hwnd && window.owner == running &&
           window.klass->kind == DialogClass;
}
static int modal_alive(u64 hwnd) {
    return own_dialog(hwnd) && dialog_state.hwnd == hwnd && dialog_state.modal &&
           !dialog_state.ending;
}
static int dialog_pixel(int value, int y) {
    // Signed MulDiv with nearest rounding and a 64-bit intermediate.
    long num = (long)value * (y ? DialogBaseY : DialogBaseX), den = y ? 8 : 4;
    long pixels = (num + (num < 0 ? -den / 2 : den / 2)) / den;
    return pixels < -2147483648l || pixels > 2147483647l ? -1 : (int)pixels;
}
static int map_dialog_rect(u64 hwnd, u64 address) {
    if (!own_dialog(hwnd))
        return error(1400);
    if (!address)
        return error(87);
    u8 *p = access_at(address, 16, R | W);
    for (unsigned i = 0; i < 4; i++) {
        // MapDialogRect adds half a unit before truncation, including
        // for negative coordinates. Use a signed wide intermediate.
        long scaled = (long)(int)decode(p + 4 * i, 4) * (i & 1 ? DialogBaseY : DialogBaseX);
        long unit = i & 1 ? 8 : 4;
        encode(p + 4 * i, 4, (scaled + unit / 2) / unit);
    }
    return 1;
}
static int end_dialog(u64 hwnd, u64 result) {
    if (!own_dialog(hwnd) || dialog_state.hwnd != hwnd || window.destroying)
        return error(1400);
    if (!dialog_state.modal)
        return error(50);
    dialog_state.result = result;
    // The current callback must finish before the window is destroyed.
    dialog_state.ending = 1;
    return 1;
}
static int dialog_push(GuestWindow *c) {
    return c && c->klass->kind == ButtonClass && button_kind(c) <= BtnDefault;
}
static void dialog_highlight(u64 hwnd, u32 id) {
    GuestWindow *c = child_control(hwnd, id);
    u64 target = dialog_push(c) ? c->hwnd : 0;
    DialogOrder order = dialog_order(hwnd, 0, 0);
    for (unsigned i = 0; i < order.count; i++) {
        c = dialog_member(hwnd, order.list[i]);
        unsigned style = order.list[i] == target ? BtnDefault : BtnPush;
        if (dialog_push(c) && button_kind(c) != style)
            call_target(c, BmSetStyle, style, 1);
    }
}
static int direct_reply(u32 msg) {
    // DLGPROC exceptions to DWLP_MSGRESULT.
    return msg == WmInitDialog || msg == 0x2e || msg == 0x2f || msg == 0x39 || msg == 0x37 ||
           (msg >= 0x133 && msg <= 0x138);
}
static u64 dialog_proc(u64 hwnd, u32 msg, u64 wp, u64 lp) {
    if (!own_dialog(hwnd))
        return error(1400);
    u8 *extra = window.extra;
    encode(extra, 8, 0);
    u64 proc = decode(extra + 8, 8);
    if (proc) {
        u64 handled = call_guest4(proc, hwnd, msg, wp, lp);
        if (direct_reply(msg))
            return handled;
        if (!own_dialog(hwnd))
            return 0;
        if (handled)
            return decode(extra, 8);
    }
    if (dialog_state.hwnd == hwnd && dialog_state.command && msg == WmCommand) {
        if (!dialog_state.ending && !window.destroying)
            dialog_state.command(hwnd, wp, lp);
        return 0;
    }
    if (dialog_state.hwnd == hwnd && msg == WmPaint &&
        (dialog_state.command || dialog_state.choices)) {
        notice_paint(dialog_state.symbol, dialog_state.command ? 48 : 62);
        return 0;
    }
    if (dialog_state.hwnd == hwnd && dialog_state.choices) {
        if (msg == WmCommand) {
            u32 choice = (u16)wp;
            if (choice == 2 && !(wp >> 16))
                choice = dialog_state.cancel;
            if (!(wp >> 16) && choice <= 11 && (dialog_state.choices & (1u << choice))) {
                u32 control = dialog_state.choices == (1u << 1) ? 2 : choice;
                GuestWindow *button = child_control(hwnd, control);
                if (button && input_enabled(button))
                    end_dialog(hwnd, choice);
            }
            return 0;
        }
        if (msg == WmClose) {
            if (dialog_state.cancel)
                post(hwnd, WmCommand, dialog_state.cancel, 0);
            return 0;
        }
    }
    switch (msg) {
    case WmInitDialog:
        return 1;
    case GetDefaultID:
        return dialog_state.hwnd == hwnd && dialog_state.default_id && !dialog_state.ending
                   ? pair16(dialog_state.default_id, HasDefaultID)
                   : 0;
    case SetDefaultID:
        if (dialog_state.hwnd != hwnd || dialog_state.ending)
            return 0;
        dialog_state.default_id = (u16)wp;
        dialog_highlight(hwnd, dialog_state.default_id);
        return 1;
    case WmNextControl: {
        if (lp)
            focus_item(hwnd, wp);
        else
            dialog_tab(hwnd, window.focused, !!wp);
        GuestWindow *c = dialog_member(hwnd, window.focused);
        if (own_dialog(hwnd))
            dialog_highlight(hwnd, dialog_push(c) ? c->control : dialog_state.default_id);
        return 1;
    }
    case WmClose: {
        GuestWindow *cancel = child_control(hwnd, 2);
        if (!cancel || input_enabled(cancel))
            post(hwnd, WmCommand, 2, cancel ? cancel->hwnd : 0);
        return 0;
    }
    }
    return window_api(ApiDefWindowProcW, (u64[]){hwnd, msg, wp, lp});
}
