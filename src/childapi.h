static u64 enum_children(const u64 *a) {
    if (!a[0] || a[0] == DesktopHandle)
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
    if (!a[0] || a[0] == DesktopHandle) {
        if (a[1])
            return error(50);
        return find_window(a[2], a[3]);
    }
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
        if (c->parent != a[0])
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
        call_target(c, WmNcDestroy, 0, 0);
        cancel_messages(c->hwnd);
        retire_child(c);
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
        destroy_messages(c);
    }
    finish_descendants(c);
    call_target(c, WmNcDestroy, 0, 0);
    cancel_messages(c->hwnd);
    retire_child(c);
    active_destruction = 0;
    return 1;
}
static void initialize_window(GuestWindow *w, WindowClass *klass, const u64 *a, PopupBox box) {
    w->owner = running;
    w->moving = 0;
    w->klass = klass;
    w->proc = klass->proc;
    w->instance = a[10];
    w->extra_bytes = klass->window_bytes;
    memset(w->extra, 0, w->extra_bytes);
    w->box = box;
    w->user_data = 0;
    w->disabled = !!(a[3] & DisabledStyle);
    w->extended = a[0];
    w->control = a[9];
    w->style = w->parent ? (u32)a[3] & ~(DisabledStyle | VisibleStyle) : 0x84000000u;
}
static int show_child(GuestWindow *c, unsigned command) {
    if (command != 0 && command != 1 && command != 5 && command != 8)
        return error(50);
    int next = command != 0, previous = c->shown;
    if (previous != next) {
        c->shown = next;
        call_target(c, WmShow, next, 0);
    }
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
    if (!valid_box(box))
        return error(87);
    if (((u32)a[3] & ~(ChildStyle | VisibleStyle | DisabledStyle)) ||
        ((u32)a[0] & ~SkipParentNotice))
        return error(50);
    GuestWindow *w = new_child(parent, process_id == guest_pid(1));
    if (!w)
        return 0;
    initialize_window(w, klass, a, box);
    w->unlinked = 1;
    wide_name(w->title, a[2]);
    klass->windows++;
    u64 handle = w->hwnd;
    CreationFrame frame = creation_frame(a, w->title);
    u64 p = frame.data;
    if (!call_target(w, WmNcCreate, 0, p)) {
        if (w->hwnd == handle)
            close_child(w, 0);
    } else if (w->hwnd == handle) {
        write_box(p - 16, box);
        if (call_target(w, WmNcCalc, 0, p - 16) || !is_client_box(p - 16, box))
            fail("unsupported child nonclient area", handle);
    }
    if (w->hwnd == handle) {
        w->unlinked = 0;
        save(p + 56, 8, a[2] ? p + 208 : 0);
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
    case WmNcCreate:
        wide_name(c->title, load(a[3] + 56, 8));
        return 1;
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
    case WmParentNotice:
    case WmMove:
    case WmSize:
    case WmShow:
    case 10:
    case 0x1f:
        return 0;
    default:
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
