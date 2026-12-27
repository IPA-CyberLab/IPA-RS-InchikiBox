// Return the same logical rectangles as the broker. Neither client
// pointers nor guest-selected coordinates are sent to the compositor.
static PopupBox bar_bounds(PopupBox client) {
    unsigned height = menu_height(LogicalDpi);
    return (PopupBox){client.x, client.y - (int)height, client.w, height - 1};
}
// Unattached bars are measured at the owner's non-client origin. The
// final divider belongs to HTMENU but is outside all item rectangles.
static int detached_bounds(AppMenu *m, u32 index, PopupBox *box) {
    Message msg = {0};
    MenuLabels labels;
    if (!pack_labels(&msg, m) || !unpack_labels(&labels, msg.data, msg.n))
        return 0;
    if (!m->measured) {
        m->measured = 1;
        last_error = 0;
    }
    FrameStyle frame = guest_frame(&window);
    frame.bar = 1;
    *box = bar_bounds(client_box(window.outer, frame));
    for (unsigned i = 0; i < index; i++)
        box->x += labels.items[i].width;
    box->w = labels.items[index].width;
    return 1;
}
static MenuPane *laid_out_popup(u64 token) {
    for (unsigned i = 0; i < bar_session.depth && i < bar_session.drawn.count; i++)
        if (bar_session.panes[i].token == token)
            return bar_session.drawn.panes + i;
    return 0;
}
static int app_item_bounds(u64 token, u32 index, PopupBox *box) {
    AppMenu *m = app_menu(token);
    if (!m || index >= m->count)
        return 0;
    if (token == window.control) {
        if (index >= current_bar.count)
            return 0;
        *box = bar_bounds(window.box);
        for (unsigned i = 0; i < index; i++)
            box->x += current_bar.items[i].width;
        box->w = current_bar.items[index].width;
        return 1;
    }
    if (!m->popup)
        return detached_bounds(m, index, box);
    MenuPane *pane = laid_out_popup(token);
    if (!pane) {
        // An unopened drop has not laid out any rows.
        *box = (PopupBox){window.box.x, window.box.y, 0, 0};
        return 1;
    }
    if (index >= pane->labels.count)
        return 0;
    MenuLabels *labels = &pane->labels;
    *box = pane->box;
    box->x++;
    box->w -= 2;
    box->y += 5;
    for (unsigned i = 0; i < index; i++)
        box->y += item_spacing(labels->items + i);
    box->h = item_spacing(labels->items + index);
    return 1;
}
static u64 bar_information(u64 hwnd, int object, u32 which, u64 address) {
    if (!hwnd || hwnd != window.hwnd)
        return error(1400);
    if (!address || load(address, 4) != 48)
        return error(87);
    PopupBox rect;
    u64 token = window.control;
    unsigned focused = 0;
    if (object == -3) { // OBJID_MENU
        if (!token)
            return 0;
        if (!which)
            rect = bar_bounds(window.box);
        else if (!app_item_bounds(token, which - 1, &rect))
            return 0;
        if (bar_session.hwnd == hwnd && bar_session.index != ContextPanel)
            focused = which == bar_session.index ? 3 : 1;
    } else if (object == -1) { // OBJID_SYSMENU
        FrameStyle f = guest_frame(&window);
        Insets pad = outside_frame(f);
        if (which > 1 || !pad.caption || !(f.style & SystemMenu) || (f.extended & ToolWindow))
            return 0;
        token = menu_token(hwnd, 0);
        if (!token)
            return 0;
        rect = (PopupBox){window.outer.x + (int)pad.edge, window.outer.y + (int)pad.edge,
                          menu_height(LogicalDpi) - 1, pad.caption - 1};
        if (menu_input.hwnd == hwnd)
            focused = 3;
    } else
        return 0;
    u8 *p = access_at(address, 48, W);
    write_box(address + 4, rect);
    encode(p + 24, 8, token);
    // There is no separate HWND for broker-rendered popups.
    encode(p + 32, 8, 0);
    encode(p + 40, 4, focused);
    return 1;
}
static u64 menu_geometry(unsigned id, const u64 *a) {
    if (id == ApiGetMenuBarInfo)
        return bar_information(a[0], (int)a[1], a[2], a[3]);
    u32 failure = id == ApiGetMenuItemRect ? 0 : ~0u;
    if (!window.hwnd || (a[0] && a[0] != window.hwnd))
        return menu_fail(failure, 1400);
    AppMenu *m = app_menu(a[1]);
    if (!m)
        return menu_fail(failure, InvalidMenu);
    if (id == ApiGetMenuItemRect) {
        PopupBox box;
        if (!a[3])
            return error(87);
        if ((!a[0] && !laid_out_popup(a[1])) || (u32)a[2] >= m->count) {
            write_box(a[3], (PopupBox){0});
            return 0;
        }
        if (!app_item_bounds(a[1], a[2], &box))
            return 0;
        write_box(a[3], box);
        return 1;
    }
    // Win64 passes POINT by value as two adjacent signed 32-bit fields.
    int x = (int)a[2], y = (int)(a[2] >> 32);
    if (m->popup && !laid_out_popup(a[1])) {
        // With no displayed popup the owner's zero-height list has
        // scroll hit regions on either side of its client origin.
        PopupBox r = window.outer;
        if (m->count && a[0] && r.w > 6 && r.h > 6 && (u32)x - (u32)r.x - 3 < r.w - 6 &&
            (u32)y - (u32)r.y - 3 < r.h - 6)
            return y < window.box.y ? (u32)-3 : (u32)-4;
        return ~0u;
    }
    for (unsigned i = 0; i < m->count; i++) {
        PopupBox item;
        if (app_item_bounds(a[1], i, &item) && (u32)x - (u32)item.x < item.w &&
            (u32)y - (u32)item.y < item.h)
            return i;
    }
    return ~0u;
}
