// Return the same logical rectangles as the broker. Neither client
// pointers nor guest-selected coordinates are sent to the compositor.
static PopupBox bar_bounds(PopupBox client) {
    unsigned height = menu_height(LogicalDpi);
    return (PopupBox){client.x, client.y - (int)height, client.w, height};
}
static int app_item_bounds(u64 token, u32 index, PopupBox *box) {
    if (token == window.control) {
        if (index >= current_bar.count)
            return 0;
        *box = bar_bounds(window.box);
        for (unsigned i = 0; i < index; i++)
            box->x += current_bar.items[i].width;
        box->w = current_bar.items[index].width;
        return 1;
    }
    if (token != bar_session.sub || index >= bar_session.choices.count || !bar_session.index ||
        bar_session.index > current_bar.count)
        return 0;
    MenuLabels *labels = &bar_session.choices;
    *box = bar_drop_bounds(&current_bar, bar_session.index, labels, window.box);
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
            return error(87);
        if (bar_session.hwnd == hwnd)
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
        return error(87);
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
        if (!a[3] || (u32)a[2] >= m->count)
            return error(87);
        if (!app_item_bounds(a[1], a[2], &box))
            return 0;
        write_box(a[3], box);
        return 1;
    }
    // Win64 passes POINT by value as two adjacent signed 32-bit fields.
    int x = (int)a[2], y = (int)(a[2] >> 32);
    for (unsigned i = 0; i < m->count; i++) {
        PopupBox item;
        if (app_item_bounds(a[1], i, &item) && (u32)x - (u32)item.x < item.w &&
            (u32)y - (u32)item.y < item.h)
            return i;
    }
    return ~0u;
}
