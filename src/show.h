// State transitions for unowned top-level windows on a single display.
// The client and the broker both validate the new dimensions. The guest
// cannot use a writable WINDOWPOS to select a different window or surface.
enum {
    Hide = 0,
    ShowNormal = 1,
    ShowMinimized = 2,
    ShowMaximized = 3,
    ShowNoActivate = 4,
    ShowCurrent = 5,
    Minimize = 6,
    ShowMinNoActive = 7,
    ShowNA = 8,
    RestorePopup = 9,
    ShowDefault = 10,
    ForceMinimize = 11,
    StateStyles = MinimizedStyle | MaximizedStyle,
    FrameChanged = 0x20,
    ShowFlag = 0x40,
    HideFlag = 0x80,
    NoCopy = 0x100,
    StateChange = 0x8000,
    ShownChange = 0x10000000,
    HiddenChange = 0x20000000
};
static int show_position(u64 hwnd, u64 pos, PopupBox *proposed, unsigned flags) {
    PopupBox box = *proposed;
    write_position(hwnd, pos, 0, box, flags);
    call_window(WmChanging, 0, pos);
    if (window.hwnd != hwnd)
        return error(1400);
    if (load(pos, 8) != hwnd || load(pos + 8, 8) || load(pos + 32, 4) != flags ||
        (int)load(pos + 16, 4) != box.x || (int)load(pos + 20, 4) != box.y)
        return error(50);
    // DefWindowProc and the application can change the tracking size
    // before WM_NCCALCSIZE. Recheck the entire proposed outer rectangle.
    box.w = load(pos + 24, 4);
    box.h = load(pos + 28, 4);
    if (box.w != proposed->w || box.h != proposed->h) {
        if ((flags & NoSize) || (window.style & MinimizedStyle))
            return error(50);
        if (!valid_outer(box, guest_frame(&window)))
            return error(87);
        *proposed = box;
    }
    return 1;
}
static int size_limits(u64 hwnd, u64 p) {
    // Win64 MINMAXINFO is a sequence of five signed POINT structures.
    u8 *data = access_at(p, 40, W);
    memset(data, 0, 40);
    encode(data, 4, IconWidth);
    encode(data + 4, 4, IconHeight);
    FrameStyle frame = guest_frame(&window);
    int regular = has_caption(frame.style);
    int outer = outside_frame(frame).edge;
    // The callback sees the whole monitor. Work area reduction, when
    // applicable, happens only after the application returns.
    encode(data + 8, 4, SurfaceWidth + 2 * outer);
    encode(data + 12, 4, ScreenHeight + 2 * outer);
    encode(data + 16, 4, -outer);
    encode(data + 20, 4, -outer);
    if (window.saved.max_x != ~0u || window.saved.max_y != ~0u) {
        encode(data + 16, 4, window.saved.max_x);
        encode(data + 20, 4, window.saved.max_y);
    }
    // A frameless popup has different tracking limits from a captioned window.
    int tool = frame.extended & ToolWindow;
    encode(data + 24, 4, tool ? 2 * outer : regular ? 136 : 2);
    encode(data + 28, 4, tool ? 2 * outer : regular ? 39 : 2);
    encode(data + 32, 4, SurfaceWidth + TrackMargin);
    encode(data + 36, 4, ScreenHeight + TrackMargin);
    call_window(WmMinMaxInfo, 0, p);
    if (window.hwnd != hwnd)
        return error(1400);
    return 1;
}
static u32 track_size(u32 value, int min, int max) {
    if ((int)value < min && min > 0)
        value = min;
    if ((int)value > max && max > 0)
        value = max;
    return value;
}
static int constrain_size(u64 hwnd, PopupBox *box) {
    if ((window.style & (StylePopup | SizingBorder)) == StylePopup)
        return 1;
    u64 p = (reg[arm ? 31 : 4] - 40) & ~7ul;
    if (!size_limits(hwnd, p))
        return 0;
    box->w = track_size(box->w, (int)load(p + 24, 4), (int)load(p + 32, 4));
    box->h = track_size(box->h, (int)load(p + 28, 4), (int)load(p + 36, 4));
    return 1;
}
// DefWindowProc is responsible for clamping writable WINDOWPOS fields.
// A procedure which intercepts the message can apply its own constraints.
static u64 changing_window(u64 addr) {
    if (!addr || load(addr, 8) != window.hwnd)
        return error(87);
    u32 flags = load(addr + 32, 4);
    if ((flags & NoSize) || (window.style & MinimizedStyle))
        return 0;
    PopupBox box = {0, 0, load(addr + 24, 4), load(addr + 28, 4)};
    if (!constrain_size(window.hwnd, &box))
        return 0;
    if (has_caption(window.style) && (window.extended & ToolWindow)) {
        Insets pad = outside_frame(guest_frame(&window));
        unsigned height = 2 * pad.edge + pad.caption;
        if (box.h < height)
            box.h = height;
    }
    save(addr + 24, 4, box.w);
    save(addr + 28, 4, box.h);
    return 0;
}
static int maximum_rect(u64 hwnd, u64 p, PopupBox *result) {
    if (!size_limits(hwnd, p))
        return 0;
    FrameStyle frame = guest_frame(&window);
    *result =
        (PopupBox){(int)load(p + 16, 4), (int)load(p + 20, 4), load(p + 8, 4), load(p + 12, 4)};
    if ((frame.style & MaximizeBox) && !(frame.extended & ToolWindow)) {
        unsigned pad = 2 * outside_frame(frame).edge;
        if (result->w == SurfaceWidth + pad)
            result->w = WorkWidth + pad;
        if (result->h == ScreenHeight + pad)
            result->h = WorkHeight + pad;
    }
    if (!valid_outer(*result, frame))
        return error(87);
    return 1;
}
static unsigned desired_state(unsigned cmd, unsigned current) {
    switch (cmd) {
    case ShowMinimized:
    case Minimize:
    case ShowMinNoActive:
        return MinimizedStyle;
    case ShowMaximized:
        return MaximizedStyle;
    case RestorePopup:
        return current == MinimizedStyle && window.saved.restore_maximized ? MaximizedStyle : 0;
    case ShowNormal:
    case ShowNoActivate:
    case ShowDefault:
        return 0;
    default:
        return current;
    }
}
static int show_transition(u64 hwnd, unsigned cmd, unsigned state, u64 pos, int prefer_zoom) {
    if (!SeparatePlanes)
        return error(50);
    if (busy_display(&window))
        return error(170);
    unsigned prior_style = window.style;
    unsigned prior = prior_style & StateStyles;
    int minimized = state == MinimizedStyle;
    int inactive = cmd == Minimize || cmd == ShowMinNoActive || cmd == ShowNoActivate;
    int activation = !inactive && !window.active;
    PopupBox before = window.outer;
    PopupBox normal = prior ? window.saved.normal_box : before;
    PopupBox next = normal;
    if (minimized)
        next = (PopupBox){Parked, Parked, IconWidth, IconHeight};
    else if (state == MaximizedStyle && !maximum_rect(hwnd, pos, &next))
        return 0;
    unsigned flags = StateChange | FrameChanged;
    if (minimized || prior == MinimizedStyle)
        flags |= NoCopy;
    if (inactive)
        flags |= NoActivate;
    if (minimized || !window.shown)
        flags |= ShowFlag;
    // WM_WINDOWPOSCHANGING already sees the proposed style. Roll it
    // back if the callback or broker rejects the proposed placement.
    window.style = (prior_style & ~StateStyles) | state;
    if (!show_position(hwnd, pos, &next, flags))
        goto rejected;
    u64 calc = pos - 56;
    write_box(calc, next);
    write_box(calc + 16, before);
    write_box(calc + 32, window.box);
    save(calc + 48, 8, pos);
    if (call_window(WmNcCalc, 1, calc) || !is_client_box(calc, drawable_box(&window, next))) {
        error(50);
        goto rejected;
    }
    if (window.hwnd != hwnd)
        return error(1400);
    if (activation && !show_position(hwnd, pos, &next, NoMove | NoSize))
        goto rejected;
    if (busy_display(&window)) {
        error(170);
        goto rejected;
    }
    unsigned order = inactive ? 0 : (minimized ? LowerPopup : RaisePopup) | ActivatePopup;
    SavedPlacement previous = window.saved;
    window.saved.normal_box = normal;
    if (state == MaximizedStyle) {
        int origin = -(int)outside_frame(guest_frame(&window)).edge;
        int standard = next.x == origin && next.y == origin;
        window.saved.max_x = standard ? -1 : next.x;
        window.saved.max_y = standard ? -1 : next.y;
    }
    window.saved.forced_hidden = 0;
    window.saved.restore_maximized =
        state == MaximizedStyle || (minimized && (prior == MaximizedStyle || prefer_zoom));
    if (minimized)
        window.saved.min_x = window.saved.min_y = Parked;
    if (!commit_box(next, 1, order)) {
        window.saved = previous;
        goto rejected;
    }
    window.minimized_active = minimized && !inactive;
    window.update = window.erase = 0;
    notify_box(order, prior == MinimizedStyle);
    if (window.hwnd != hwnd)
        return error(1400);
    if (!minimized)
        expose_window(&window);
    flags &= ~ShowFlag;
    if (!inactive && (minimized || (state == MaximizedStyle && prior != MinimizedStyle)))
        flags |= NoOrder;
    write_position(hwnd, pos, 0, next, flags);
    call_window(WmChanged, 0, pos);
    if (!minimized && window.hwnd == hwnd)
        erase_now(&window);
    last_error = 0;
    return 1;
rejected:
    if (window.hwnd == hwnd)
        window.style = prior_style;
    return 0;
}
static int change_visibility(u64 hwnd, unsigned cmd, u64 pos) {
    int was = window.shown, active = window.active;
    // Forcing a background window to hide can leave the owning
    // thread's active window and focus unchanged.
    int keep_focus = cmd == ForceMinimize && active && !window.front;
    // On a window owned by the calling thread the observed force
    // operation hides the popup. Cross-thread force is unsupported.
    int shown = cmd != Hide && cmd != ForceMinimize;
    if (!shown && !was)
        return 1;
    if (was && shown && cmd != ShowNA && cmd != ShowNoActivate)
        return 1;
    int inactive = !shown || cmd == ShowNA || cmd == ShowNoActivate;
    call_window(WmShow, shown, 0);
    if (window.hwnd != hwnd)
        return error(1400);
    PopupBox box = window.outer;
    unsigned flags = NoMove | NoSize | (shown ? ShowFlag : HideFlag);
    if (inactive)
        flags |= NoActivate | (cmd == ShowNA ? 0 : NoOrder);
    if (!show_position(hwnd, pos, &box, flags))
        return 0;
    if (was != shown) {
        int prior_force = window.saved.forced_hidden;
        window.saved.forced_hidden = cmd == ForceMinimize;
        if (!(keep_focus ? commit_box(box, shown, 0)
                         : submit_box(box, shown, inactive ? 0 : RaisePopup | ActivatePopup))) {
            if (window.hwnd == hwnd)
                window.saved.forced_hidden = prior_force;
            return 0;
        }
        if (window.hwnd != hwnd)
            return error(1400);
        if (shown && !(window.style & MinimizedStyle))
            expose_window(&window);
        flags |= NoClientSize | NoClientMove;
        if (!(window.extended & ToolWindow))
            flags |= shown ? ShownChange : HiddenChange;
        write_position(hwnd, pos, 0, box, flags);
        call_window(WmChanged, 0, pos);
        if (shown && !(window.style & MinimizedStyle) && window.hwnd == hwnd)
            erase_now(&window);
    }
    if ((shown && cmd != ShowNoActivate) ||
        (!shown && !keep_focus && (active || window.minimized_active)))
        last_error = 0;
    if (window.hwnd == hwnd)
        window.saved.forced_hidden = cmd == ForceMinimize;
    return 1;
}
static int request_state(u32 command, int prefer_zoom) {
    if (command > ForceMinimize)
        return error(50);
    if (window.owner != running)
        return error(5);
    if (window.moving || window.destroying || active_destruction)
        return error(170);
    unsigned prior = window.style & StateStyles;
    unsigned state = desired_state(command, prior);
    u64 pos = (reg[arm ? 31 : 4] - 40) & ~7ul;
    u64 hwnd = window.hwnd;
    window.moving = 1;
    int ok = state == prior ? change_visibility(window.hwnd, command, pos)
                            : show_transition(window.hwnd, command, state, pos, prefer_zoom);
    if (window.hwnd != hwnd)
        return error(1400);
    window.moving = 0;
    return ok;
}
static int request_show(u32 command) {
    return request_state(command, 0);
}
static int show_popup(u32 command) {
    // ShowWindow reports the *previous* visible state, not success.
    // Preserve the nonzero BOOL measured for these Win64 popups.
    int before = window.shown;
    return request_show(command) && before ? 0x18 : 0;
}
static int toggle_icon(int opening) {
    if (window.owner != running)
        return error(5);
    if (opening && !(window.style & MinimizedStyle))
        return 1;
    return request_show(opening ? RestorePopup : ShowMinimized);
}
