// Called after checking this connection's own published HWND. No
// FindWindow lookup or cross-process handle is accepted here.
static void present_tray(void) {
    if (!frame_serial) {
        send_workspace();
        return;
    }
    u8 dirty[TallHeight] = {0};
    memset(dirty + tray_y() - 32, 1, TrayCell + 32);
    output_workspace(compose_rows(dirty));
}
static void tray_release(unsigned hit) {
    if (tray_pressed == hit)
        tray_pressed = 0;
    if (tray_selected == hit)
        tray_selected = 0;
    if (tray_return == hit)
        tray_return = 0;
}
static unsigned tray_forget(unsigned owner, u32 hwnd, int exiting) {
    unsigned changed = 0;
    for (unsigned i = 0; i < TraySlots; i++) {
        TrayItem *t = tray_items + i;
        if (!t->window || t->owner != owner || (!exiting && t->window != hwnd))
            continue;
        changed |= !t->hidden;
        tray_release(i + 1);
        *t = (TrayItem){0};
    }
    if (changed)
        tray_hot = capture_owner || buttons ? 0 : tray_hit();
    return changed;
}
static u32 tray_request(unsigned owner, Message *m) {
    u64 hwnd = m->value;
    unsigned command = m->a, id = m->b, flags = m->c, n = m->n;
    m->n = m->value = 0;
    if (!workspace || !frames || owner >= frames->owners)
        return 50;
    if (!hwnd || hwnd != desk[owner].id)
        return 1400;
    if (m->inherit || command > TrayRect || (flags & ~TrayFields) ||
        (command >= TrayRemove && flags))
        return 87;
    if (n != (flags & TrayPicture ? TrayPacket : flags & TrayTip ? TrayTile : TrayHeader))
        return 87;

    unsigned slot = TraySlots, available = TraySlots, owned = 0;
    for (unsigned i = 0; i < TraySlots; i++) {
        const TrayItem *t = tray_items + i;
        if (!t->window && available == TraySlots)
            available = i;
        if (!t->window || t->owner != owner)
            continue;
        owned++;
        if (t->window == hwnd && t->id == id)
            slot = i;
    }
    if (command == TrayAdd) {
        if (slot != TraySlots)
            return 183;
        if (owned >= 2 || available == TraySlots)
            return 1816;
        slot = available;
    } else if (slot == TraySlots)
        return 1168;
    TrayItem *item = tray_items + slot;
    unsigned arg = decode(m->data, 4);
    if (command == TrayFocus) {
        // Only the actual target of the most recent operator action
        // may hand focus back. The caller cannot begin navigation.
        if (item->hidden || popup_disabled[owner])
            return 1168;
        if (tray_return != slot + 1 || buttons || tray_buttons || capture_owner)
            return 5;
        tray_selected = tray_return;
        tray_return = 0;
        present_tray();
        m->value = 1;
        return 0;
    }
    if (command == TrayRect) {
        if (item->hidden)
            return 1168;
        int x = tray_x(slot), y = tray_y();
        encode(m->data, 4, x);
        encode(m->data + 4, 4, y);
        encode(m->data + 8, 4, x + TrayCell);
        encode(m->data + 12, 4, y + TrayCell);
        m->n = 16;
        m->value = 1;
        return 0;
    }
    unsigned visible = item->window && !item->hidden;
    if (command == TrayRemove)
        *item = (TrayItem){0};
    else if (command == TrayVersion) {
        if ((arg && arg != 3 && arg != 4) || (arg == 4 && id > 0xffff))
            return 50;
        item->version = arg;
    } else {
        unsigned state = decode(m->data + 4, 4), mask = decode(m->data + 8, 4);
        if ((flags & TrayState) && mask & ~1u)
            return 50;
        if ((flags & TrayMessage) && (arg < 0x400 || arg >= 0xc000))
            return 87;
        if ((flags & TrayTip) && !font_data)
            return 50;
        if (flags & TrayTip) {
            unsigned j = 0;
            while (j < TrayUnits) {
                unsigned c = decode(m->data + TrayHeader + 2 * j, 2);
                if (!c)
                    break;
                if (c < 32 || (c >= 0xd800 && c < 0xe000))
                    return 50;
                j++;
            }
            if (j == TrayUnits)
                return 87;
        }
        // Complete every check before replacing either the visible or the
        // hidden state. In particular, a rejected change keeps the old image.
        item->window = hwnd;
        item->owner = owner;
        item->id = id;
        if (flags & TrayMessage)
            item->callback = arg;
        if ((flags & TrayState) && (mask & 1))
            item->hidden = state & 1;
        if (flags & TrayTip) {
            memcpy(item->tip, m->data + TrayHeader, sizeof item->tip);
            item->showtip = !!(flags & TrayShowTip);
        } else if (flags & TrayShowTip)
            item->showtip = 1;
        if (flags & TrayPicture) {
            memcpy(item->tile, m->data + TrayTile, sizeof item->tile);
            item->picture = 1;
        }
    }
    if (!item->window || item->hidden)
        tray_release(slot + 1);
    if (visible || (item->window && !item->hidden)) {
        tray_hot = capture_owner || buttons ? 0 : tray_hit();
        present_tray();
    }
    m->value = 1;
    return 0;
}
// An icon action is a posted notification. It does not authorize
// activating another window or injecting input into another owner's queue.
static int tray_post(unsigned hit, unsigned event, u32 time, u32 point) {
    TrayItem *t = tray_items + hit - 1;
    if (!t->callback || !t->window || t->hidden)
        return 0;
    DeskWindow *w = desk + t->owner;
    if (w->id != t->window || popup_disabled[t->owner])
        return 0;
    u32 wp = t->id, lp = event;
    if (t->version == 4) {
        wp = point;
        lp |= t->id << 16;
    }
    // Keep successive moves from exhausting the queue before a press.
    DeskPost *p = 0;
    if (w->count && event == 0x200) {
        DeskPost *last = &w->posts[(w->head + w->count - 1) % PostedLimit];
        if (last->code == t->callback && decode(last->parameters + 8, 8) == lp &&
            (t->version == 4 || decode(last->parameters, 8) == wp))
            p = last;
    }
    if (!p) {
        if (w->count == PostedLimit)
            return 0;
        p = &w->posts[(w->head + w->count++) % PostedLimit];
    }
    p->code = t->callback;
    p->time = time;
    encode(p->parameters, 8, wp);
    encode(p->parameters + 8, 8, lp);
    input_changes[t->owner] |= QsPosted;
    return 1;
}
static void tray_callback(unsigned hit, unsigned event, u32 time) {
    if (tray_post(hit, event, time, cursor_position) &&
        (event == 0x400 || event == 0x7b ||
         (tray_items[hit - 1].version != 4 && (event == 0x202 || event == 0x205))))
        tray_return = hit;
}
static int tray_eligible(unsigned index) {
    const TrayItem *item = tray_items + index;
    return item->window && !item->hidden && item->callback && !popup_disabled[item->owner];
}
// Slots run right to left. A blank starting point selects the first
// visible item at the corresponding edge, even with gaps in the list.
static void tray_step(unsigned current, int left) {
    unsigned i = current ? current - 1 : left ? TraySlots - 1 : 0;
    for (unsigned n = 0; n < TraySlots; n++) {
        i = (i + (left ? 1 : TraySlots - 1)) % TraySlots;
        if (tray_eligible(i)) {
            tray_selected = i + 1;
            return;
        }
    }
    tray_selected = 0;
}
static void tray_activate(int menu, u32 time) {
    unsigned hit = tray_selected;
    TrayItem *item = tray_items + hit - 1;
    u32 point = pair16(tray_x(hit - 1), tray_y());
    if (item->version >= 3) {
        if (!tray_post(hit, menu ? 0x7b : 0x401, time, point))
            return;
    } else {
        // The legacy shell reports both keyboard actions as a right
        // click. Reserve room for the entire pair before posting either.
        if (desk[item->owner].count > PostedLimit - 2 || !tray_post(hit, 0x204, time, point) ||
            !tray_post(hit, 0x205, time, point))
            return;
    }
    tray_return = hit;
    tray_selected = 0;
}
static int tray_navigation(const u8 *record, u32 time) {
    unsigned before = tray_selected;
    int begin = record[0] == SwitchRecord && record[1] == FocusNotification;
    if (!begin && !before && !tray_return)
        return 0;
    if ((record[0] & 0xfe) == 128 && pointer_action(record) == MovePointer)
        return 0;
    tray_return = 0;
    int consumed = begin;
    if (begin) {
        if (!buttons && !tray_buttons && !capture_owner && !input_wait.owner)
            tray_step(0, 1);
    } else if (record[0] == SwitchRecord || (record[0] & 0xfe) == 128) {
        // A switch, pointer button, or cancellation exits the shell
        // first. The original action still goes to its normal handler.
        tray_selected = 0;
    } else if (before) {
        // Do not leak text, unrecognized keys or modifiers to the
        // foreground process while the operator is choosing an icon.
        consumed = 1;
        unsigned mods = (record[0] & 0xfe) == StrokeRecord ? record[1] : 0;
        unsigned key = record[0] < 2                        ? record[1]
                       : (record[0] & 0xfe) == StrokeRecord ? record[2]
                                                            : 0;
        if (!tray_eligible(before - 1) || capture_owner || (!mods && key == 27))
            tray_selected = 0;
        else if (!mods && (key == 37 || key == 39 || key == 36 || key == 35))
            tray_step(key <= 36 ? 0 : before, key == 37 || key == 35);
        else if (mods == WithShift && key == 0x79)
            tray_activate(1, time);
        else if (!mods && (key == 13 || key == 32))
            tray_activate(0, time);
    }
    if (before != tray_selected)
        present_tray();
    return consumed;
}
static int tray_input(unsigned action, u32 time) {
    unsigned before = tray_hot, pressed = tray_buttons;
    unsigned hit = !capture_owner && !buttons && action != CancelPointer ? tray_hit() : 0;
    tray_hot = hit;
    int consumed = !!pressed || !!hit;
    if (action == CancelPointer) {
        tray_buttons = tray_pressed = 0;
    } else if (action == LeftDown || action == RightDown) {
        if (!pressed)
            tray_pressed = hit;
        if (consumed)
            tray_buttons |= action == LeftDown ? 1 : 2;
        if (hit && tray_pressed == hit)
            tray_callback(hit, action == LeftDown ? 0x201 : 0x204, time);
    } else if (action == LeftUp || action == RightUp) {
        unsigned bit = action == LeftUp ? 1 : 2;
        if ((pressed & bit) && hit && hit == tray_pressed) {
            tray_callback(hit, action == LeftUp ? 0x202 : 0x205, time);
            if (tray_items[hit - 1].version == 4)
                tray_callback(hit, action == LeftUp ? 0x400 : 0x7b, time);
        }
        tray_buttons &= ~bit;
        if (!tray_buttons)
            tray_pressed = 0;
    } else if (hit && action == MovePointer && (!pressed || hit == tray_pressed))
        tray_callback(hit, 0x200, time);
    if (before != tray_hot || (!!pressed != !!tray_buttons && hit))
        present_tray();
    return consumed;
}
