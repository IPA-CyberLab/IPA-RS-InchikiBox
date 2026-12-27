// A single UI thread owns a drag. Feed captured input back through its own
// message queue. No broker waits inside a guest callback.
typedef struct {
    u64 hwnd;
    PopupBox initial;
    int hit, x, y;
    int keyboard, pointer_x, pointer_y;
    int min_w, min_h, max_w, max_h;
} FrameDrag;
static FrameDrag tracking;
static int drag_window(u64 hwnd, PopupBox next) {
    if (!hwnd || hwnd != window.hwnd)
        return error(1400);
    PopupBox old = window.outer;
    if (next.x == old.x && next.y == old.y && next.w == old.w && next.h == old.h)
        return 1;
    return move_window(&window, ApiMoveWindow, (u64[]){hwnd, next.x, next.y, next.w, next.h, 1});
}
static int drag_resize(int hit) {
    return hit >= HitLeft && hit <= HitBottomRight;
}
static int drag_geometry(int hit) {
    return hit == HitTitle || drag_resize(hit);
}
static u64 finish_tracking(int cancel, u32 point) {
    FrameDrag previous = tracking;
    tracking.hwnd = 0;
    if (!previous.hwnd || window.hwnd != previous.hwnd)
        return 0;
    if (capture_window == previous.hwnd)
        release_pointer();
    if (window.hwnd != previous.hwnd || tracking.hwnd || window.destroying)
        return 0;
    if (drag_geometry(previous.hit)) {
        if (cancel && !(window.style & StateStyles))
            drag_window(previous.hwnd, previous.initial);
        if (window.hwnd == previous.hwnd)
            call_window(WmExitSizeMove, 0, 0);
    } else if (!cancel && !window.disabled) {
        FrameStyle f = guest_frame(&window);
        int zoom = !!(window.style & MaximizedStyle);
        int hit = frame_hit(f, window.outer, zoom, (short)point, (short)(point >> 16));
        if (hit == previous.hit && button_enabled(f, hit) &&
            (hit != HitClose || authorized_command(SystemClose))) {
            unsigned cmd = hit == HitClose     ? SystemClose
                           : hit == HitMinimum ? SystemMinimize
                           : zoom              ? SystemRestore
                                               : SystemMaximize;
            call_window(WmSystemCommand, cmd, point);
        }
    }
    return 0;
}
static int drag_bound(int size, int min, int max) {
    return size < min ? min : size > max ? max : size;
}
static u64 begin_tracking(int hit, u32 point) {
    FrameStyle frame = guest_frame(&window);
    if (tracking.hwnd || window.disabled || !window.hwnd || !window.front || !window.active ||
        !framed_style(frame) || (window.style & MinimizedStyle))
        return 0;
    if (drag_geometry(hit) && (window.style & MaximizedStyle))
        return 0;
    FrameDrag d = {.hwnd = window.hwnd,
                   .initial = window.outer,
                   .hit = hit,
                   .x = (short)point,
                   .y = (short)(point >> 16)};
    if (drag_resize(hit)) {
        if (!(frame.style & SizingBorder))
            return 0;
        u64 p = (reg[arm ? 31 : 4] - 40) & ~7ul;
        if (!size_limits(d.hwnd, p) || tracking.hwnd)
            return 0;
        Insets pad = frame_insets(frame);
        int dx = pad.edge * 2, dy = dx + (int)pad.caption;
        d.min_w = drag_bound((int)load(p + 24, 4), dx + 1, dx + SurfaceWidth);
        d.min_h = drag_bound((int)load(p + 28, 4), dy + 1, dy + ScreenHeight);
        d.max_w = drag_bound((int)load(p + 32, 4), d.min_w, dx + SurfaceWidth);
        d.max_h = drag_bound((int)load(p + 36, 4), d.min_h, dy + ScreenHeight);
    }
    take_pointer(&window);
    if (window.hwnd != d.hwnd || capture_window != d.hwnd || tracking.hwnd)
        return 0;
    tracking = d;
    if (drag_geometry(hit))
        call_window(WmEnterSizeMove, 0, 0);
    return 0;
}
static u64 track_command(u32 command, u32 point) {
    unsigned edge = command & 15;
    if ((command & 0xfff0) == SystemMove && edge == HitTitle)
        return begin_tracking(HitTitle, point);
    if ((command & 0xfff0) == SystemSize && edge >= 1 && edge <= 8)
        return begin_tracking(HitLeft + edge - 1, point);
    if (!edge && !tracking.hwnd) {
        int resize = (command & 0xfff0) == SystemSize;
        begin_tracking(resize ? HitBottomRight : HitTitle, point);
        if (tracking.hwnd) {
            tracking.keyboard = resize ? 2 : 1;
            tracking.pointer_x = tracking.x;
            tracking.pointer_y = tracking.y;
        }
        return 0;
    }
    return error(50);
}
static u64 frame_press(unsigned hit, u32 point) {
    if (hit == HitTitle)
        return call_window(WmSystemCommand, SystemMove | hit, point);
    if (drag_resize(hit))
        return call_window(WmSystemCommand, SystemSize | (hit - HitLeft + 1), point);
    if (button_enabled(guest_frame(&window), hit))
        return begin_tracking(hit, point);
    if (hit == HitSystem)
        return call_window(WmSystemCommand, SystemMouseMenu | HitSystem, point);
    return 0;
}
static PopupBox drag_box(FrameDrag d, int x, int y) {
    PopupBox b = d.initial;
    int dx = x - d.x, dy = y - d.y, hit = d.hit;
    if (hit == HitTitle) {
        b.x += dx;
        b.y += dy;
        return b;
    }
    int left = hit == HitLeft || hit == HitTopLeft || hit == HitBottomLeft;
    int right = hit == HitRight || hit == HitTopRight || hit == HitBottomRight;
    int top = hit == HitTop || hit == HitTopLeft || hit == HitTopRight;
    int bottom = hit == HitBottom || hit == HitBottomLeft || hit == HitBottomRight;
    if (left || right) {
        int width = drag_bound((int)b.w + (left ? -dx : dx), d.min_w, d.max_w);
        if (left)
            b.x += (int)b.w - width;
        b.w = width;
    }
    if (top || bottom) {
        int height = drag_bound((int)b.h + (top ? -dy : dy), d.min_h, d.max_h);
        if (top)
            b.y += (int)b.h - height;
        b.h = height;
    }
    return b;
}
static u64 track_pointer(unsigned message, u32 local) {
    FrameDrag d = tracking;
    if (d.hwnd != window.hwnd || d.hwnd != capture_window || window.disabled)
        return finish_tracking(1, 0);
    int x = window.box.x + (short)local, y = window.box.y + (short)(local >> 16);
    if (message == 0x202)
        return finish_tracking(0, pair16(x, y));
    if (!drag_geometry(d.hit))
        return 0;
    PopupBox next = drag_box(d, x, y);
    u64 p = (reg[arm ? 31 : 4] - 16) & ~7ul;
    write_box(p, next);
    int resize = drag_resize(d.hit);
    call_window(resize ? WmSizing : WmMoving, resize ? d.hit - HitLeft + 1 : 0, p);
    if (d.hwnd != tracking.hwnd || window.hwnd != d.hwnd || capture_window != d.hwnd)
        return 0;
    // The guest may adjust the proposed RECT, including either edge.
    u32 l = load(p, 4), t = load(p + 4, 4), r = load(p + 8, 4), b = load(p + 12, 4);
    next = (PopupBox){(int)l, (int)t, r - l, b - t};
    if (!valid_outer(next, guest_frame(&window)) || !drag_window(d.hwnd, next))
        return finish_tracking(1, 0);
    return 0;
}
static int drag_keys(unsigned message, u32 key) {
    if (!tracking.hwnd)
        return 0;
    if (message == WmKeyDown && key == 27) {
        finish_tracking(1, 0);
        return 1;
    }
    if (!tracking.keyboard)
        return 0;
    if (message == 0x201 || (message == WmKeyDown && key == 13)) {
        finish_tracking(0, 0);
        return 1;
    }
    if (message != WmKeyDown)
        return 0;
    if (key < 37 || key > 40)
        return 1;
    if (tracking.keyboard == 2) {
        static const int direction[] = {HitLeft, HitTop, HitRight, HitBottom};
        tracking.hit = direction[key - 37];
        tracking.keyboard = 3;
    } else if (tracking.keyboard == 3) {
        // Once an edge is selected, the first key on the other axis
        // selects a corner. Reversing direction then shrinks that edge.
        int hit = tracking.hit;
        if ((hit == HitLeft || hit == HitRight) && (key == 38 || key == 40))
            tracking.hit = (key == 38 ? HitTopLeft : HitBottomLeft) + (hit == HitRight);
        if ((hit == HitTop || hit == HitBottom) && (key == 37 || key == 39))
            tracking.hit = (hit == HitTop ? HitTopLeft : HitBottomLeft) + (key == 39);
    }
    int dx = key == 37 ? -8 : key == 39 ? 8 : 0;
    int dy = key == 38 ? -8 : key == 40 ? 8 : 0;
    tracking.pointer_x = drag_bound(tracking.pointer_x + dx, -16384, 16383);
    tracking.pointer_y = drag_bound(tracking.pointer_y + dy, -16384, 16383);
    track_pointer(0x200,
                  pair16(tracking.pointer_x - window.box.x, tracking.pointer_y - window.box.y));
    return 1;
}
