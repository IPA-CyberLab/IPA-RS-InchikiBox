// Win64 WINDOWINFO and WINDOWPLACEMENT contain only 32- or 16-bit fields.
// Desktop and work area share an origin. A client may start inside its outer frame.
enum { InfoBytes = 60, PlacementBytes = 44, SetMinimum = 1, RestoreMaximized = 2 };
static u32 placement_state(u32 style) {
    return style & MinimizedStyle ? 2 : style & MaximizedStyle ? 3 : 1;
}
typedef struct {
    PopupBox box;
    SavedPlacement saved;
    u32 style, extended, status, stamp, bar;
} WindowSnapshot;
static int snapshot_popup(u64 hwnd, WindowSnapshot *out) {
    Message req = {.op = InspectPopup, .value = hwnd, .a = 1};
    if (!rpc(&req))
        return 0;
    if (req.n != PopupInfoBytes || !unpack_placement(req.data, &out->saved))
        fail("invalid popup placement response", hwnd);
    out->bar = !!(req.c & PopupBar);
    out->box = popup_box(req.a, req.b);
    out->style =
        (u32)decode(req.data + SavedBytes + 8, 4) | (req.c & PopupVisible ? VisibleStyle : 0) |
        (req.c & PopupDisabled ? DisabledStyle : 0) | (req.c & PopupIconic ? MinimizedStyle : 0) |
        (req.c & PopupZoomed ? MaximizedStyle : 0);
    out->extended = decode(req.data + SavedBytes + 12, 4);
    out->stamp = decode(req.data + SavedBytes, 4);
    out->status = decode(req.data + SavedBytes + 4, 4);
    return 1;
}
static int read_window_info(const WindowSnapshot *w, u64 out) {
    if (!out)
        return error(87);
    // Both reference sizes and malformed sizes have fixed-size output.
    // The caller's cbSize remains untouched, even when it is wrong.
    if (load(out, 4) != InfoBytes)
        last_error = 87;
    PopupBox box = w->box;
    u8 *p = access_at(out, InfoBytes, W);
    write_box(out + 4, box);
    FrameStyle frame = {w->style, w->extended, w->bar};
    if (!(w->style & (ChildStyle | MinimizedStyle)))
        box = client_box(box, frame);
    if (w->style & MinimizedStyle)
        box.w = box.h = 0;
    write_box(out + 20, box);
    encode(p + 36, 4, w->style);
    // GetWindowInfo exposes extra bits for a shown window, including
    // a shown child of a hidden parent. Keep the creation flags separate.
    u32 visible = w->style & VisibleStyle ? (w->style & ChildStyle ? 0x800u : 0x20000800u) : 0;
    encode(p + 40, 4, w->extended | visible | (w->saved.forced_hidden ? 0x20000000u : 0));
    encode(p + 44, 4, w->status);
    // WINDOWINFO.cxWindowBorders excludes the sunken client edge.
    frame.extended &= ~ClientEdge;
    unsigned edge = w->style & ChildStyle ? 0 : frame_insets(frame).edge;
    encode(p + 48, 4, edge);
    encode(p + 52, 4, edge);
    encode(p + 56, 4, w->stamp);
    return 1;
}
static int read_placement(const WindowSnapshot *w, u64 out) {
    if (!out)
        return error(87);
    u8 *p = access_at(out, PlacementBytes, W);
    encode(p, 4, PlacementBytes);
    encode(p + 4, 4, w->saved.restore_maximized ? RestoreMaximized : 0);
    encode(p + 8, 4, placement_state(w->style));
    encode(p + 12, 4, w->saved.min_x);
    encode(p + 16, 4, w->saved.min_y);
    encode(p + 20, 4, w->saved.max_x);
    encode(p + 24, 4, w->saved.max_y);
    write_box(out + 28,
              w->style & (MinimizedStyle | MaximizedStyle) ? w->saved.normal_box : w->box);
    return 1;
}
static int set_placement(GuestWindow *w, u64 addr) {
    if (!addr || load(addr, 4) != PlacementBytes)
        return error(87);
    if (w->owner != running)
        return error(5);
    if (w->moving || w->destroying || active_destruction)
        return error(170);
    // Copy first. The window procedure can change the caller's input
    // buffer or destroy this window during a position notification.
    u8 p[PlacementBytes];
    memcpy(p, access_at(addr, sizeof p, R), sizeof p);
    u32 flags = decode(p + 4, 4), show = decode(p + 8, 4);
    if (flags & ~(SetMinimum | RestoreMaximized) || show > ShowDefault ||
        (w->parent && show != Hide && show != ShowNormal && show != ShowCurrent && show != ShowNA))
        return error(50);
    u32 x = decode(p + 28, 4), y = decode(p + 32, 4);
    PopupBox box = {(int)x, (int)y, decode(p + 36, 4) - x, decode(p + 40, 4) - y};
    if (!(w->parent ? valid_box(box) : valid_outer(box, guest_frame(w))))
        return error(87);
    if (busy_display(w))
        return error(170);
    u64 hwnd = w->hwnd;
    unsigned prior = w->style & StateStyles;
    PopupBox old_normal = w->saved.normal_box;
    u32 mx = w->saved.min_x, my = w->saved.min_y, zx = w->saved.max_x, zy = w->saved.max_y;
    if (!prior) {
        w->moving = 1;
        int ok = adjust_position(w, 0, box, NoOrder | NoActivate);
        if (w->hwnd != hwnd)
            return error(1400);
        w->moving = 0;
        if (!ok)
            return 0;
    } else {
        // Preserve the current zoom or parked rectangle. A subsequent
        // restore must use the newly supplied normal coordinates.
        w->saved.normal_box = box;
    }
    if (prior != MinimizedStyle) {
        w->saved.min_x = decode(p + 12, 4);
        w->saved.min_y = decode(p + 16, 4);
    }
    if (prior != MaximizedStyle) {
        w->saved.max_x = decode(p + 20, 4);
        w->saved.max_y = decode(p + 24, 4);
    }
    if (w->parent) {
        show_child(w, show);
        return w->hwnd == hwnd ? w->shown == !!show : error(1400);
    }
    int no_change = desired_state(show, prior) == prior && !!show == w->shown;
    if (request_state(show, flags & RestoreMaximized))
        return no_change ? publish_saved() : 1;
    if (w->hwnd == hwnd) {
        w->saved.normal_box = old_normal;
        w->saved.min_x = mx;
        w->saved.min_y = my;
        w->saved.max_x = zx;
        w->saved.max_y = zy;
    }
    return 0;
}
static u64 window_information(unsigned id, const u64 *a) {
    GuestWindow *w = local_window(a[0]);
    WindowSnapshot info;
    if (id == ApiGetWindowInfo || id == ApiGetWindowPlacement) {
        if (w) {
            info = (WindowSnapshot){
                window_extent(w), w->saved,         current_style(w),          w->extended,
                w->active,        creator_stamp(w), !w->parent && !!w->control};
            if (id == ApiGetWindowInfo && w->parent)
                screen_box(w, &info.box);
        } else if (a[0] == DesktopHandle)
            return error(50);
        else if (!snapshot_popup(a[0], &info))
            return 0;
        return id == ApiGetWindowInfo ? read_window_info(&info, a[1]) : read_placement(&info, a[1]);
    }
    if (!w) {
        PopupBox box;
        unsigned flags;
        if (!inspect_popup(a[0], &box, &flags))
            return 0;
        if (id == ApiIsIconic || id == ApiIsZoomed)
            return !!(flags & (id == ApiIsIconic ? PopupIconic : PopupZoomed));
        return error(id == ApiSetWindowPlacement ? 5 : 50);
    }
    switch (id) {
    case ApiSetWindowPlacement:
        return set_placement(w, a[1]);
    case ApiIsIconic:
        return !!(current_style(w) & MinimizedStyle);
    case ApiIsZoomed:
        return !!(current_style(w) & MaximizedStyle);
    default:
        fail("unknown window information", id);
    }
}
