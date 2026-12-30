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
static unsigned tray_forget(unsigned owner, u32 hwnd, int exiting) {
    unsigned changed = 0;
    for (unsigned i = 0; i < TraySlots; i++) {
        TrayItem *t = tray_items + i;
        if (!t->window || t->owner != owner || (!exiting && t->window != hwnd))
            continue;
        changed |= !t->hidden;
        if (tray_pressed == i + 1)
            tray_pressed = 0;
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
    if (m->inherit || command > TrayRect || command == TrayFocus || (flags & ~TrayFields) ||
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
    if ((!item->window || item->hidden) && tray_pressed == slot + 1)
        tray_pressed = 0;
    if (visible || (item->window && !item->hidden)) {
        tray_hot = capture_owner || buttons ? 0 : tray_hit();
        present_tray();
    }
    m->value = 1;
    return 0;
}
// An icon action is a posted notification. It does not authorize
// activating another window or injecting input into another owner's queue.
static void tray_callback(unsigned hit, unsigned event, u32 time) {
    TrayItem *t = tray_items + hit - 1;
    if (!t->callback || !t->window || t->hidden)
        return;
    DeskWindow *w = desk + t->owner;
    if (w->id != t->window || popup_disabled[t->owner])
        return;
    u32 wp = t->id, lp = event;
    if (t->version == 4) {
        wp = cursor_position;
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
            return;
        p = &w->posts[(w->head + w->count++) % PostedLimit];
    }
    p->code = t->callback;
    p->time = time;
    encode(p->parameters, 8, wp);
    encode(p->parameters + 8, 8, lp);
    input_changes[t->owner] |= QsPosted;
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
