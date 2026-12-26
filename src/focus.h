// A thread's active and focused windows need not be the desktop foreground.
// Each client can currently own just one top-level window.
enum { WmActivate = 6, WmSetFocus = 7, WmKillFocus = 8, WmNcActivate = 0x86 };
static void publish_focus(void) {
    Message req = {
        .op = PublishFocus, .value = window.hwnd, .a = window.active | (window.focused << 1)};
    if (!rpc(&req))
        fail("cannot publish focus", window.hwnd);
    window.front = req.b;
}
static void focus_change(int enabled) {
    if (!window.hwnd || enabled == window.focused)
        return;
    window.focused = enabled;
    publish_focus();
    call_window(enabled ? WmSetFocus : WmKillFocus, 0, 0);
}
static void activate_popup(unsigned mode) {
    u64 hwnd = window.hwnd;
    if (!hwnd || !!mode == window.active)
        return;
    if (!mode && !call_window(WmNcActivate, 0, 0))
        return;
    if (hwnd != window.hwnd)
        return;
    if (mode) {
        window.active = 1;
        publish_focus();
        call_window(WmNcActivate, window.front, 0);
        if (hwnd == window.hwnd && window.active)
            call_window(WmActivate, mode, 0);
    } else {
        call_window(WmActivate, 0, 0);
        if (hwnd == window.hwnd) {
            window.active = 0;
            if (window.focused)
                focus_change(0);
            else
                publish_focus();
        }
    }
}
static u64 focus_api(unsigned id, u64 hwnd) {
    int ours = window.hwnd && window.owner == running;
    int focus = id == ApiGetFocus || id == ApiSetFocus;
    u64 previous = ours && (focus ? window.focused : window.active) ? window.hwnd : 0;
    if (id == ApiGetFocus || id == ApiGetActiveWindow)
        return previous;
    if (hwnd && (!ours || hwnd != window.hwnd))
        return error(1400);
    if (hwnd && (window.disabled || window.destroying))
        return error(87);
    if (ours) {
        if (!hwnd && !focus && !window.front)
            return 0;
        if (hwnd || !focus)
            activate_popup(!!hwnd);
        if (focus && (!hwnd || window.hwnd == hwnd))
            focus_change(!!hwnd);
    }
    return previous;
}
static u64 gui_thread(unsigned id, u64 out) {
    if (!out || load(out, 4) != 72)
        return error(87);
    unsigned flags = 0;
    u64 hwnd = 0;
    if (id != thread_id(running) || (window.hwnd && running == window.owner)) {
        Message m = {.op = ReadGuiThread, .a = id};
        hwnd = rpc(&m);
        if (!hwnd)
            return 0;
        flags = m.b;
    }
    u8 *p = access_at(out, 72, W);
    memset(p + 4, 0, 68);
    if (flags & 1)
        encode(p + 8, 8, hwnd);
    if (flags & 2)
        encode(p + 16, 8, hwnd);
    if (flags & 4)
        encode(p + 24, 8, hwnd);
    return 1;
}
enum { WmMouseActivate = 0x21, WmNcHitTest = 0x84 };
static int bring_forward(u64 hwnd, int click) {
    if (!hwnd || hwnd != window.hwnd || running != window.owner)
        return error(1400);
    Message m = {.op = PromotePopup, .a = click, .value = hwnd};
    if (!rpc(&m))
        return 0;
    if (!window.active)
        activate_popup(click ? 2 : 1);
    else if (!window.front) {
        window.front = 1;
        call_window(WmNcActivate, 1, 0);
    }
    return window.hwnd == hwnd && window.active && window.front;
}
// Defer hit activation until WM_MOUSEACTIVATE has decided both activation
// and whether the initiating button press should be put in the queue.
static int mouse_activate(u32 message, u32 point) {
    u64 h = window.hwnd;
    if (window.active && window.front)
        return 1;
    int hit = call_window(WmNcHitTest, 0, point);
    if (window.hwnd != h)
        return 0;
    if (hit != 1)
        fail("unsupported non-client hit", hit);
    u32 decision = call_window(WmMouseActivate, h, pair16(hit, message));
    if (window.hwnd != h)
        return 0;
    if (decision < 1 || decision > 4)
        fail("WM_MOUSEACTIVATE result", decision);
    if (decision <= 2 && !bring_forward(h, 1))
        return 0;
    return decision == 1 || decision == 3;
}
