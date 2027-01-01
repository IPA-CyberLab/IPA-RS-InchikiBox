// Callbacks may destroy or reorder windows. Take one bounded snapshot,
// then check the lifetime of each handle without holding a broker lock.
static u64 enum_windows(u64 proc, u64 param) {
    if (!window_callback(proc))
        return 0;
    Message m = {.op = ListWindows};
    if (!rpc(&m))
        return 0;
    if (m.n % 4)
        fail("window list size", m.n);
    for (unsigned i = 0; i < m.n; i += 4) {
        u32 hwnd = decode(m.data + i, 4);
        Message alive = {.op = IdentifyWindow, .value = hwnd};
        if (rpc(&alive) && !(u32)call_guest4(proc, hwnd, param, 0, 0))
            return 0;
    }
    return 1;
}
static u64 enum_children(const u64 *a) {
    if (!a[0])
        return enum_windows(a[1], a[2]);
    if (a[0] == DesktopHandle)
        return error(50);
    if (!local_window(a[0]))
        return error(1400);
    if (!window_callback(a[1]))
        return 0;
    u64 list[ChildLimit];
    unsigned count = collect_descendants(a[0], list, 0);
    if (!count)
        return 0;
    for (unsigned i = 0; i < count; i++) {
        if (child_by_id(list[i]) && !(u32)call_guest4(a[1], list[i], a[2], 0, 0))
            return 0;
    }
    return 1;
}
static u64 find_child_window(const u64 *a) {
    if (!a[0] || a[0] == DesktopHandle)
        return find_window(a[1], a[2], a[3]);
    if (!local_window(a[0]))
        return error(1400);
    unsigned start = 0;
    if (a[1]) {
        GuestWindow *prev = child_by_id(a[1]);
        if (!prev || prev->parent != a[0])
            return error(1400);
        start = child_window_index(a[1]) + 1;
    }
    u16 name[64], title[64];
    if (a[2] >= 65536)
        wide_name(name, a[2]);
    if (a[3])
        wide_name(title, a[3]);
    for (unsigned i = start; i < child_count; i++) {
        GuestWindow *c = ordered_child(i);
        if (c->unlinked || c->parent != a[0])
            continue;
        if (a[2] && (a[2] < 65536 ? a[2] != c->klass->atom : !class_equals(name, c->klass->name)))
            continue;
        if (!a[3] || class_equals(title, c->title))
            return c->hwnd;
    }
    return 0;
}
static u64 item_api(unsigned id, const u64 *a) {
    GuestWindow *w = local_window(a[0]);
    if (!w)
        return error(1400);
    if (id == ApiGetDlgCtrlID)
        return (u32)w->control;
    GuestWindow *c = child_control(w->hwnd, a[1]);
    if (!c) {
        if (id == ApiGetDlgItemTextW && a[2] && (int)a[3] > 0)
            save(a[2], 2, 0);
        return error(1421);
    }
    switch (id) {
    case ApiGetDlgItem:
        return c->hwnd;
    case ApiGetDlgItemTextW:
        return call_target(c, WmGetText, (u32)a[3], a[2]);
    case ApiSetDlgItemTextW:
        return call_target(c, WmSetText, 0, a[2]);
    case ApiSendDlgItemMessageW:
        return call_target(c, a[2], a[3], a[4]);
    default:
        fail("unexpected control request", id);
    }
}
static void child_notice(GuestWindow *c, unsigned event) {
    if (c->extended & SkipParentNotice)
        return;
    GuestWindow *parent = local_window(c->parent);
    if (parent && !parent->destroying)
        call_target(parent, WmParentNotice, pair16(event, c->control), c->hwnd);
}
static void cancel_messages(u64 hwnd) {
    cancel_partial_chars(hwnd);
    for (unsigned i = 0; i < TimerLimit; i++)
        if (timers[i].hwnd == hwnd)
            timers[i].id = 0;
    MessageQueue *q = queues + window.owner;
    unsigned used = 0;
    for (unsigned i = 0; i < q->count; i++)
        if (q->items[i].hwnd != hwnd)
            q->items[used++] = q->items[i];
    q->count = used;
}
// Notify parents before descendants. Do not invalidate any handle in this
// subtree until every WM_DESTROY callback has finished.
static void destroy_messages(GuestWindow *w) {
    call_target(w, WmDestroy, 0, 0);
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *c = ordered_child(i);
        if (c->parent == w->hwnd && !c->destroying) {
            c->destroying = 1;
            destroy_messages(c);
        }
    }
}
static void finish_child(GuestWindow *c) {
    c->unlinked = 1;
    if (capture_window == c->hwnd)
        clear_pointer(0);
    call_target(c, WmNcDestroy, 0, 0);
    retire_child_caret(c);
    cancel_messages(c->hwnd);
    release_ime(c);
    release_drawing(c);
    retire_child(c);
}
static void finish_descendants(GuestWindow *w) {
    for (;;) {
        GuestWindow *c = 0;
        for (unsigned i = 0; i < child_count; i++)
            if (ordered_child(i)->parent == w->hwnd) {
                c = ordered_child(i);
                break;
            }
        if (!c)
            break;
        finish_descendants(c);
        finish_child(c);
    }
}
static int close_child(GuestWindow *c, int complete) {
    if (running != c->owner)
        return error(5);
    if (c->destroying || active_destruction)
        return error(170);
    active_destruction = 1;
    c->destroying = 1;
    if (complete) {
        child_notice(c, WmDestroy);
        if (window.focused == c->hwnd || child_of(c->hwnd, window.focused))
            move_focus(c->parent);
        destroy_messages(c);
    }
    GuestWindow *parent = local_window(c->parent);
    int shown = c->shown;
    PopupBox old = c->box;
    finish_descendants(c);
    finish_child(c);
    active_destruction = 0;
    if (shown && parent && !parent->destroying) {
        damage_parent(parent, parent_rect(old));
        erase_now(parent);
    }
    return 1;
}
static void initialize_window(GuestWindow *w, WindowClass *klass, const u64 *a, PopupBox box) {
    w->owner = running;
    w->moving = w->background_due = w->erase = 0;
    w->klass = klass;
    w->proc = klass->proc;
    w->ansi = klass->ansi;
    w->instance = a[10];
    w->extra_bytes = klass->window_bytes;
    memset(w->extra, 0, w->extra_bytes);
    w->box = box;
    w->saved = initial_placement(box);
    w->minimized_active = w->initial_layout = 0;
    w->user_data = 0;
    w->disabled = !!(a[3] & DisabledStyle);
    w->extended = a[0];
    w->control = a[9];
    w->outer = box;
    if (w->parent) {
        w->style = (u32)a[3] & ~(DisabledStyle | VisibleStyle);
    } else {
        FrameStyle frame = frame_style(a[3], a[0]);
        w->style = frame.style;
        w->extended = frame.extended;
        w->box = client_box(box, guest_frame(w));
    }
}
static int show_child(GuestWindow *c, unsigned command) {
    if (command != 0 && command != 1 && command != 5 && command != 8)
        return error(50);
    int next = command != 0, previous = c->shown;
    if (previous == next && (!next || command != 8))
        return previous;
    if (c->moving || c->destroying)
        return error(170);
    c->moving = 1;
    u64 hwnd = c->hwnd;
    call_target(c, WmShow, next, 0);
    if (c->hwnd != hwnd)
        return previous;
    PopupBox screen;
    int parent_shown = screen_box(local_window(c->parent), &screen);
    unsigned flags = NoMove | NoSize | NoOrder | NoActivate | (next ? 0x40u : 0x80u);
    u64 pos = (reg[arm ? 31 : 4] - 40) & ~7ul;
    if (parent_shown) {
        write_position(hwnd, pos, 0, c->box, flags);
        call_target(c, WmChanging, 0, pos);
        if (c->hwnd != hwnd)
            return previous;
        if (load(pos, 8) != hwnd || load(pos + 32, 4) != flags)
            fail("unsupported change during child ShowWindow", hwnd);
    }
    if (next != previous) {
        c->shown = next;
        refresh_child_caret(c);
        if (!next)
            discard_update(c);
        damage_parent(local_window(c->parent), parent_rect(c->box));
        if (parent_shown) {
            write_position(hwnd, pos, 0, c->box, flags | NoClientSize | NoClientMove);
            call_target(c, WmChanged, 0, pos);
        }
        if (c->hwnd == hwnd && parent_shown)
            erase_now(local_window(c->parent));
        if (!next && c->hwnd == hwnd && window.focused == hwnd)
            move_focus(c->parent);
    }
    if (c->hwnd == hwnd)
        c->moving = 0;
    return previous;
}
static u64 create_child(const u64 *a, WindowClass *klass) {
    if (!a[8])
        return error(1406);
    GuestWindow *parent = local_window(a[8]);
    if (!parent || parent->destroying)
        return error(1400);
    if (active_destruction)
        return error(170);
    if (parent->owner != running)
        return error(5);
    PopupBox box = {(int)a[4], (int)a[5], a[6], a[7]};
    // For dropdowns cy includes the hidden menu. Only the closed
    // selection field participates in child layout and hit testing.
    if (klass->kind == ComboClass) {
        if (!box.h || box.h > MaxHeight)
            return error(87);
        box.h = ComboFieldHeight + ComboBorder;
    }
    if (!valid_box(box))
        return error(87);
    u32 allowed = ChildStyle | VisibleStyle | DisabledStyle | GroupStyle | TabStyle;
    if (klass->kind == ButtonClass) {
        allowed |= 0x400f;
        if ((a[3] & 15) == 8 || (a[3] & 15) > 9)
            return error(50);
    } else if (klass->kind == StaticClass) {
        allowed |= 0x31f | StaticNoPrefix;
        unsigned type = a[3] & 31;
        if (type == 3 || type == 10 || type > 12)
            return error(50);
    } else if (klass->kind == EditClass) {
        if (!control_storage)
            return error(8);
        allowed |= 3 | StyleBorder | EUpper | ELower | EPassword | EAutoH | EKeepSelection |
                   EReadOnly | ENumber;
        if (a[3] & EMulti)
            allowed |= EMulti | EAutoV | EWantReturn;
        if ((a[3] & 3) == 3 || (a[3] & (EUpper | ELower)) == (EUpper | ELower))
            return error(50);
    } else if (klass->kind == ComboClass) {
        if (!control_storage)
            return error(8);
        if ((a[3] & 3) != ComboDropList ||
            (a[3] & (ComboUpper | ComboLower)) == (ComboUpper | ComboLower))
            return error(50);
        allowed |= ComboDropList | ComboSort | ComboStrings | ComboFreeHeight | ComboUpper |
                   ComboLower | 0x40 | 0x80 | 0x800 | 0x1000 | 0x100000 | 0x200000 | 0x800000;
    } else if (klass->kind == ListClass) {
        if (!control_storage)
            return error(8);
        allowed |= LNotify | LSort | LNoRedraw | LMulti | LStrings | LFreeHeight | LExtended |
                   LNoSel | LWantKeys;
        if (!(a[3] & LFreeHeight) && box.h >= ListDefaultHeight)
            box.h -= box.h % ListDefaultHeight;
    }
    if (((u32)a[3] & ~allowed) || ((u32)a[0] & ~SkipParentNotice))
        return error(50);
    GuestWindow *w = new_child(parent, process_slot());
    if (!w)
        return 0;
    initialize_window(w, klass, a, box);
    w->unlinked = 1;
    if (klass->kind == ComboClass) {
        // Scrolling and the border belong to the associated drop list.
        w->style = (w->style | ComboStrings) & ~0xb00000u;
        combo_initialize(&control_storage->slots[w - children].combo, (unsigned)a[7]);
        w->title[0] = 0;
    } else if (klass->kind == EditClass) {
        // The edit buffer is independent of the short caption kept for
        // child lookup. WM_CREATE receives the original, untruncated text.
        edit_initialize(&control_storage->slots[w - children].edit, w->style);
        for (unsigned i = 0; i < 63 && a[2]; i++) {
            w->title[i] = load(a[2] + 2 * i, 2);
            if (!w->title[i])
                break;
        }
    } else {
        if (klass->kind == ListClass)
            list_initialize(&control_storage->slots[w - children].list);
        wide_name(w->title, a[2]);
    }
    klass->windows++;
    u64 handle = w->hwnd;
    CreationFrame frame = creation_frame(a, w->title);
    u64 p = frame.data;
    if (!call_target(w, WmNcCreate, 0, p)) {
        if (w->hwnd == handle)
            close_child(w, 0);
    } else if (w->hwnd == handle) {
        w->unlinked = 0;
        write_box(p - 16, box);
        if (call_target(w, WmNcCalc, 0, p - 16) || !is_client_box(p - 16, box))
            fail("unsupported child nonclient area", handle);
    }
    if (w->hwnd == handle) {
        save(p + 56, 8, klass->kind == EditClass ? a[2] : a[2] ? p + 208 : 0);
        if ((u32)call_target(w, WmCreate, 0, p) == 0xffffffffu && w->hwnd == handle)
            close_child(w, 1);
    }
    reg[arm ? 31 : 4] = frame.top;
    if (w->hwnd == handle)
        call_target(w, WmSize, 0, pair16(w->box.w, w->box.h));
    if (w->hwnd == handle)
        call_target(w, WmMove, 0, pair16(w->box.x, w->box.y));
    if (w->hwnd == handle)
        child_notice(w, WmCreate);
    if (w->hwnd == handle && (a[3] & VisibleStyle))
        show_child(w, 5);
    return w->hwnd == handle ? handle : 0;
}
static u64 child_default(GuestWindow *c, const u64 *a) {
    switch ((u32)a[1]) {
    case ImeComposition:
    case ImeCharacter:
        return ime_default(c, a);
    case WmSysKeyDown:
    case WmSysKeyUp:
    case WmSysChar:
    case WmMouseActivate:
    case WmWheel:
        return call_target(local_window(c->parent), a[1], a[2], a[3]);
    case WmNcHitTest: {
        PopupBox box;
        screen_box(c, &box);
        return (u32)((short)a[3] - box.x) < box.w && (u32)((short)(a[3] >> 16) - box.y) < box.h;
    }
    case WmNcCreate:
        wide_name(c->title, load(a[3] + 56, 8));
        return 1;
    case WmPaint:
        return default_paint(c);
    case WmErase:
        return erase_class(c, a[2]);
    case WmGetText:
        return copy_label(c->title, a[3], a[2]);
    case WmTextLength: {
        unsigned i = 0;
        while (c->title[i])
            i++;
        return i;
    }
    case WmSetText:
        wide_name(c->title, a[3]);
        return 1;
    case WmChanged:
        return position_changed(c, a[3]);
    case WmClose:
        close_child(c, 1);
        return 0;
    case WmNcDestroy:
        c->title[0] = 0;
        return 0;
    case WmCreate:
    case WmNcCalc:
    case WmChanging:
    case WmDestroy:
    case WmCode: // No control-specific key policy in DefWindowProc.
    case WmParentNotice:
    case WmCommand:
    case WmMove:
    case WmSize:
    case WmShow:
    case 10:
    case WmSetFocus:
    case WmKillFocus:
    case 0x215:
    case 0x200:
    case 0x201:
    case 0x202:
    case 0x204:
    case 0x205:
    case WmKeyDown:
    case WmKeyUp:
    case ImeStart:
    case ImeEnd:
    case ImeSetContext:
    case ImeNotify:
    case Character:
        return 0;
    case 0x2e:
    case 0x2f:
        return -1;
    case 0x1f:
        if (capture_window == c->hwnd)
            release_pointer();
        return 0;
    default:
        // WM_APP through 0xbfff are private to the application. An
        // unhandled message here has no system-defined default action.
        if ((u32)a[1] >= 0x8000 && (u32)a[1] < 0xc000)
            return 0;
        fail("unsupported default child message", a[1]);
    }
}
static u64 child_window_api(GuestWindow *w, unsigned id, const u64 *a) {
    if (w->owner != running)
        return error(5);
    switch (id) {
    case ApiScreenToClient:
        return map_points(0, a[0], a[1], 1, 1);
    case ApiClientToScreen:
        return map_points(a[0], 0, a[1], 1, 1);
    case ApiEnableWindow: {
        int previous = w->disabled, disabled = !(u32)a[1];
        if (disabled)
            call_target(w, 0x1f, 0, 0);
        if (w->hwnd != a[0])
            return error(1400);
        if (previous != disabled) {
            w->disabled = disabled;
            if (disabled && window.focused == w->hwnd)
                move_focus(0);
            if (w->hwnd == a[0])
                call_target(w, 10, !disabled, 0);
        }
        return previous;
    }
    case ApiMoveWindow:
    case ApiSetWindowPos:
        return move_window(w, id, a);
    case ApiShowWindow:
        return show_child(w, a[1]);
    case ApiDefWindowProcW:
        return child_default(w, a);
    case ApiDestroyWindow:
        return close_child(w, 1);
    default:
        return error(50);
    }
}
