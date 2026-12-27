// Keyboard and pointer selection. Return immediately after synchronous
// notifications. The parent may have replaced the child or emptied a list.
static void list_select_input(GuestWindow *c, int at, int extend, int toggle, int drag) {
    ListData *b = list_data(c);
    if (!list_index(b, at))
        return;
    int old = b->caret;
    b->caret = at;
    if (!multi_list(c)) {
        b->current = b->anchor = at;
    } else if (c->style & LExtended) {
        if (!extend && !drag)
            b->anchor = at;
        if (!list_index(b, b->anchor))
            b->anchor = list_index(b, old) ? old : at;
        if (toggle && !extend && !drag)
            b->items[at].selected ^= 1;
        else {
            if (!toggle)
                list_choose(b, 0, b->count - 1, 0);
            int left = at < b->anchor ? at : b->anchor;
            int right = at > b->anchor ? at : b->anchor;
            list_choose(b, left, right, 1);
        }
    } else if (toggle && !drag) {
        b->items[at].selected ^= 1;
        b->anchor = at;
    }
    list_reveal(b, list_rows(b, c->box.h), at);
    list_change(c);
}
static void list_key(GuestWindow *c, unsigned m, u32 key) {
    ListData *b = list_data(c);
    if (!b->count || !input_enabled(c))
        return;
    int route = -1;
    // WM_CHARTOITEM applies only to owner-drawn lists without strings.
    if (m == WmKeyDown && (c->style & LWantKeys)) {
        u64 id = c->hwnd;
        GuestWindow *parent = local_window(c->parent);
        if (!parent || parent->destroying)
            return;
        route = (int)call_target(parent, 0x2e, pair16(key, b->caret), id);
        if (c->hwnd != id || !b->count || route < -1 || (route >= 0 && !list_index(b, route)))
            return;
    }
    int target = list_index(b, b->caret) ? b->caret : 0, old = b->current;
    int amount = list_rows(b, c->box.h);
    int page = amount > 1 ? amount - 1 : 1;
    int extended = (c->style & LExtended) != 0;
    int shift = (queues[running].keys[16] & 128) != 0, ctrl = (queues[running].keys[17] & 128) != 0;
    if (route >= 0) {
        target = route;
    } else if (m == Character) {
        u16 ch = key;
        if (ch < 32)
            return;
        target = list_find(b, target, &ch, 1, 0);
        if (target < 0)
            return;
    } else {
        switch (key) {
        case 33:
            target -= page;
            break;
        case 34:
            target += page;
            break;
        case 35:
            target = b->count - 1;
            break;
        case 36:
            target = 0;
            break;
        case 37:
        case 38:
            if (multi_list(c) || old >= 0)
                --target;
            break;
        case 39:
        case 40:
            if (multi_list(c) || old >= 0)
                ++target;
            break;
        case 32:
            break;
        default:
            return;
        }
    }
    if (target < 0)
        target = 0;
    if (target >= b->count)
        target = b->count - 1;
    if (extended && ctrl && !shift && key != 32) {
        b->caret = target;
        list_reveal(b, amount, target);
        list_change(c);
    } else
        list_select_input(c, target, shift, extended ? ctrl : key == 32, 0);
    if (multi_list(c) || old != b->current)
        list_event(c, LbnChange);
}
static u64 list_scroll_message(GuestWindow *c, unsigned m, u64 w, u64 l) {
    ListData *b = list_data(c);
    int rows = list_rows(b, c->box.h), at = b->top;
    if (m == WmWheel) {
        // A list without WS_VSCROLL consumes plain wheel messages without
        // moving its origin. Modified events propagate to the parent.
        if (w & 12) {
            child_default(c, (u64[]){c->hwnd, m, w, l});
            return 0;
        }
        return 1;
    } else {
        int page = rows > 1 ? rows - 1 : 1;
        switch ((u16)w) {
        case 0:
            --at;
            break;
        case 1:
            ++at;
            break;
        case 2:
            at -= page;
            break;
        case 3:
            at += page;
            break;
        case 4:
        case 5:
            at = (u16)(w >> 16);
            break;
        case 6:
            at = 0;
            break;
        case 7:
            at = b->count;
            break;
        case 8:
            return 0;
        default:
            return error(50);
        }
    }
    int old = b->top;
    list_scroll(b, rows, at);
    if (old != b->top)
        list_change(c);
    return 0;
}
static u64 list_pointer(GuestWindow *c, u32 m, u64 w, u64 l) {
    (void)w;
    u64 id = c->hwnd;
    ListData *b = list_data(c);
    if (m == 0x1f) {
        if (capture_window == id)
            release_pointer();
        return 0;
    }
    if (m == 0x215) {
        if (b->dragging) {
            b->dragging = 0;
            list_event(c, LbnCancel);
        }
        return 0;
    }
    if (m == 0x202) {
        if (!b->dragging)
            return 0;
        if ((c->style & LExtended) && b->dragging == 2)
            list_select_input(c, b->caret, 1, 0, 1);
        b->dragging = 0;
        if (capture_window == id)
            release_pointer();
        if (c->hwnd == id)
            list_event(c, LbnChange);
        return 0;
    }
    if (m == 0x200 && (!b->dragging || capture_window != id))
        return 0;
    if (m == 0x201 || m == 0x203) {
        if (!input_enabled(c))
            return 0;
        focus_api(ApiSetFocus, id);
        if (c->hwnd != id || window.focused != id)
            return 0;
        if (!control_hit(c, l) || list_point(c, l) >> 16)
            return 0;
        if (m == 0x203) {
            list_event(c, LbnDouble);
            return 0;
        }
        if (capture_window != id)
            take_pointer(c);
        if (c->hwnd != id || capture_window != id)
            return 0;
        b->dragging = 1;
    }
    if (b->count) {
        int at = (u16)list_point(c, l);
        int toggle = (c->style & LExtended) ? !!(queues[running].keys[17] & 128) : 1;
        int shift = !!(queues[running].keys[16] & 128);
        if (m == 0x200 && (c->style & LExtended)) {
            b->caret = at;
            b->dragging = 2;
            list_change(c);
        } else
            list_select_input(c, at, shift, toggle, m == 0x200);
    }
    return 0;
}
