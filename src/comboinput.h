// A command is synchronous. The parent can delete the control, change its
// items or request another selection before the command returns.
static u64 combo_owner;
static GuestWindow *dropped_combo(void) {
    GuestWindow *c = combo_owner ? child_by_id(combo_owner) : 0;
    return c && c->klass->kind == ComboClass && !c->destroying && combo_data(c)->open ? c : 0;
}
// Work in root client coordinates, even for a nested combo box. Both
// composition and hit testing use this same clipped rectangle.
static PopupBox combo_menu(GuestWindow *c) {
    ComboData *d = combo_data(c);
    PopupBox box;
    if (!screen_box(c, &box) || !d->open)
        return (PopupBox){0};
    int x = box.x - window.box.x, y = box.y - window.box.y;
    int width = combo_width(c), line = d->list.height;
    int across = window.box.w, tall = window.box.h;
    if (x + (int)box.w <= 0 || x >= across || y + (int)box.h <= 0 || y >= tall)
        return (PopupBox){0};
    if (width > across)
        width = across;
    if (x + width > across)
        x = across - width;
    if (x < 0)
        x = 0;
    int rows = combo_rows(d);
    if (rows > d->list.count)
        rows = d->list.count;
    int height = rows * line + 2;
    int below = tall - y - (int)box.h;
    int above = below < height && y > below, space = above ? y : below;
    if (space < 3)
        return (PopupBox){0};
    if (height > space)
        height = space;
    return (PopupBox){x, above ? y - height : y + (int)box.h, width, height};
}
static void combo_show(GuestWindow *c, int show, int accept) {
    ComboData *d = combo_data(c);
    u64 id = c->hwnd;
    if (d->transition || d->open == (unsigned)show)
        return;
    d->transition = 1;
    if (show) {
        GuestWindow *previous = dropped_combo();
        if (previous)
            combo_show(previous, 0, 0);
        if (c->hwnd != id)
            return;
        control_event(c, CbnDropdown);
        if (c->hwnd != id || d->open)
            return;
        if (dropped_combo()) {
            d->transition = 0;
            return;
        }
        combo_owner = id;
        d->open = 1;
        d->hot = -1;
        d->transition = 0;
    } else {
        control_event(c, accept ? CbnAccept : CbnCancel);
        if (c->hwnd != id || !d->open)
            return;
        if (combo_owner == id)
            combo_owner = 0;
        d->open = d->tracking = d->transition = 0;
        d->hot = -1;
        if (capture_window == id)
            release_pointer();
        if (c->hwnd != id)
            return;
        control_event(c, CbnClose);
    }
    if (c->hwnd == id)
        change_control(c);
}
static void combo_choose(GuestWindow *c, int at) {
    ListData *b = list_data(c);
    if (!list_index(b, at))
        return;
    u64 id = c->hwnd;
    combo_data(c)->hot = -1;
    list_set_current(c, at);
    if (!combo_data(c)->open)
        control_event(c, CbnAccept);
    if (c->hwnd == id)
        control_event(c, CbnChange);
}
static void combo_key(GuestWindow *c, u32 m, u64 key) {
    ComboData *d = combo_data(c);
    ListData *b = &d->list;
    int at = b->current, rows = combo_rows(d);
    if (m == Character) {
        u16 letter = key;
        if (letter >= 32)
            combo_choose(c, list_find(b, at, &letter, 1, 0));
        return;
    }
    switch ((u32)key) {
    case 13:
    case 27:
        if (d->open)
            combo_show(c, 0, key == 13);
        return;
    case 0x73:
        if (!d->extended)
            combo_show(c, !d->open, 1);
        return;
    case 36:
        at = 0;
        break;
    case 35:
        at = b->count - 1;
        break;
    case 33:
        at -= rows > 1 ? rows - 1 : 1;
        break;
    case 34:
        at += rows > 1 ? rows - 1 : 1;
        break;
    case 38:
    case 37:
        at--;
        break;
    case 40:
        if (!d->open && d->extended) {
            combo_show(c, 1, 0);
            return;
        }
        at++;
        break;
    case 39:
        at++;
        break;
    default:
        return;
    }
    if (at < 0)
        at = 0;
    if (at >= b->count)
        at = b->count - 1;
    if (at != b->current)
        combo_choose(c, at);
}
// Retain the fractional motion from high-resolution pointing devices.
// Re-evaluate the live selection after each synchronous notification.
static int combo_wheel(GuestWindow *c, u64 w) {
    if (w & 12)
        return 0;
    u64 id = c->hwnd;
    ComboData *d = combo_data(c);
    int delta = (short)(w >> 16);
    if ((delta < 0 && d->wheel > 0) || (delta > 0 && d->wheel < 0))
        d->wheel = 0;
    int motion = d->wheel + delta;
    d->wheel = motion % 120;
    for (int i = motion / 120; i && c->hwnd == id; i += i > 0 ? -1 : 1)
        combo_key(c, WmKeyDown, i > 0 ? 38 : 40);
    return 1;
}
static GuestWindow *combo_target(u32 message, u32 point) {
    GuestWindow *c = dropped_combo();
    if (!c || message == 0x1f)
        return c;
    PopupBox r = combo_menu(c);
    int x = (int)(point & 65535) - window.box.x;
    int y = (int)(point >> 16) - window.box.y;
    if ((unsigned)(x - r.x) < r.w && (unsigned)(y - r.y) < r.h)
        return c;
    if ((message == 0x201 || message == 0x204) && !control_hit(c, local_point(c, point)))
        combo_show(c, 0, 0);
    return 0;
}
static int combo_point(GuestWindow *c, u64 point) {
    PopupBox r = combo_menu(c), box;
    if (r.w <= 2 || r.h <= 2 || !screen_box(c, &box))
        return -1;
    int x = (short)point + box.x - window.box.x - r.x - 1;
    int y = (short)(point >> 16) + box.y - window.box.y - r.y - 1;
    if ((unsigned)x >= r.w - 2 || (unsigned)y >= r.h - 2)
        return -1;
    ListData *b = list_data(c);
    int at = b->top + y / (int)b->height;
    return list_index(b, at) ? at : -1;
}
static void combo_pointer(GuestWindow *c, u32 m, u64 l) {
    u64 id = c->hwnd;
    ComboData *d = combo_data(c);
    if (m == 0x1f || m == 0x215) {
        if (m == 0x1f || d->tracking) {
            d->tracking = 0;
            combo_show(c, 0, 0);
        }
        return;
    }
    int at = d->open ? combo_point(c, l) : -1;
    if (m == 0x200) {
        if (d->open && d->hot != at) {
            d->hot = at;
            change_control(c);
        }
        return;
    }
    if (m == 0x201 || m == 0x203) {
        if (!input_enabled(c))
            return;
        focus_api(ApiSetFocus, id);
        if (c->hwnd != id || window.focused != id)
            return;
        if (at >= 0 && d->open) {
            d->tracking = 2;
            d->hot = at;
            change_control(c);
        } else if (control_hit(c, l)) {
            combo_show(c, !d->open, 0);
            if (c->hwnd != id || !d->open)
                return;
            d->tracking = 1;
        } else
            return;
        if (capture_window != id)
            take_pointer(c);
    } else if (m == 0x202 && d->tracking) {
        int from_menu = d->tracking == 2;
        d->tracking = 0;
        if (capture_window == id)
            release_pointer();
        if (c->hwnd != id || !d->open)
            return;
        if (list_index(&d->list, at)) {
            int changed = at != d->list.current;
            list_set_current(c, at);
            combo_show(c, 0, 1);
            if (changed && c->hwnd == id)
                control_event(c, CbnChange);
        } else if (from_menu || !control_hit(c, l))
            combo_show(c, 0, 0);
    }
}
