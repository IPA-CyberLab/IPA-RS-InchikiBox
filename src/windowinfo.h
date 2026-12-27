// Win64 WINDOWINFO and WINDOWPLACEMENT contain only 32- or 16-bit fields.
// The desktop uses frameless windows and shares its origin with the work area.
enum { InfoBytes = 60, PlacementBytes = 44, SetMinimum = 1, RestoreMaximized = 2 };
static u32 placement_state(u32 style) {
    return style & MinimizedStyle ? 2 : style & MaximizedStyle ? 3 : 1;
}
static int read_window_info(GuestWindow *w, u64 out) {
    if (!out)
        return error(87);
    // Both reference sizes and malformed sizes have fixed-size output.
    // The caller's cbSize remains untouched, even when it is wrong.
    if (load(out, 4) != InfoBytes)
        last_error = 87;
    PopupBox box;
    screen_box(w, &box);
    u8 *p = access_at(out, InfoBytes, W);
    write_box(out + 4, box);
    write_box(out + 20, box);
    encode(p + 36, 4, current_style(w));
    // GetWindowInfo exposes extra bits for a shown window, including
    // a shown child of a hidden parent. Keep the creation flags separate.
    u32 visible = w->shown ? (w->parent ? 0x800u : 0x20000800u) : 0;
    encode(p + 40, 4, w->extended | visible | (w->forced_hidden ? 0x20000000u : 0));
    encode(p + 44, 4, w->active && w->front);
    encode(p + 48, 8, 0);
    encode(p + 56, 2, w->klass->atom);
    // Win64 PE images tested with a 6.0 subsystem report creator 5.0.
    encode(p + 58, 2, exe.subsystem_version > 0x500 ? 0x500 : exe.subsystem_version);
    return 1;
}
static int read_placement(GuestWindow *w, u64 out) {
    if (!out)
        return error(87);
    u8 *p = access_at(out, PlacementBytes, W);
    encode(p, 4, PlacementBytes);
    encode(p + 4, 4, w->restore_maximized ? RestoreMaximized : 0);
    encode(p + 8, 4, placement_state(current_style(w)));
    encode(p + 12, 4, w->min_x);
    encode(p + 16, 4, w->min_y);
    encode(p + 20, 4, w->max_x);
    encode(p + 24, 4, w->max_y);
    write_box(out + 28, w->style & (MinimizedStyle | MaximizedStyle) ? w->normal_box : w->box);
    return 1;
}
static int set_placement(GuestWindow *w, u64 addr) {
    if (!addr || load(addr, 4) != PlacementBytes)
        return error(87);
    if (w->owner != running)
        return error(5);
    if (w->style & StateStyles)
        return error(50);
    if (w->moving || w->destroying || active_destruction)
        return error(170);
    // Copy first. The window procedure can change the caller's input
    // buffer or destroy this window during a position notification.
    u8 p[PlacementBytes];
    memcpy(p, access_at(addr, sizeof p, R), sizeof p);
    u32 flags = decode(p + 4, 4), show = decode(p + 8, 4);
    if (flags & ~(SetMinimum | RestoreMaximized) || (show && show != 1 && show != 5 && show != 8))
        return error(50);
    u32 x = decode(p + 28, 4), y = decode(p + 32, 4);
    PopupBox box = {(int)x, (int)y, decode(p + 36, 4) - x, decode(p + 40, 4) - y};
    if (!valid_box(box))
        return error(87);
    u64 hwnd = w->hwnd;
    w->moving = 1;
    int ok = adjust_position(w, 0, box, NoOrder | NoActivate);
    if (w->hwnd != hwnd)
        return error(1400);
    w->moving = 0;
    if (!ok)
        return 0;
    w->min_x = decode(p + 12, 4);
    w->min_y = decode(p + 16, 4);
    w->max_x = decode(p + 20, 4);
    w->max_y = decode(p + 24, 4);
    if (w->parent)
        show_child(w, show);
    else {
        show_popup(show);
    }
    if (w->hwnd != hwnd)
        return error(1400);
    return w->shown == !!show;
}
static u64 window_information(unsigned id, const u64 *a) {
    GuestWindow *w = local_window(a[0]);
    if (!w) {
        PopupBox box;
        unsigned flags;
        if (!inspect_popup(a[0], &box, &flags))
            return 0;
        if (id == ApiIsIconic || id == ApiIsZoomed)
            return !!(flags & (id == ApiIsIconic ? PopupIconic : PopupZoomed));
        return error(50);
    }
    switch (id) {
    case ApiGetWindowInfo:
        return read_window_info(w, a[1]);
    case ApiGetWindowPlacement:
        return read_placement(w, a[1]);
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
