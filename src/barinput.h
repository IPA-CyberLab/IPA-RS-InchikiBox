static int attachable_bar(u64 handle) {
    AppMenu *m = app_menu(handle);
    if (!m)
        return error(InvalidMenu);
    if (m->parent || m->popup)
        return error(87);
    return 1;
}
static int pack_labels(Message *msg, const AppMenu *m) {
    _Static_assert(1 + BarEntries * (2 + 2 * LabelUnits) <= FileBytes, "menu wire payload");
    if (m->count > BarEntries)
        return error(8);
    unsigned off = msg->n;
    if (off >= FileBytes)
        return error(8);
    msg->data[off++] = m->count;
    for (unsigned i = 0; i < m->count; i++) {
        const AppItem *p = m->item + i;
        if (off > FileBytes - 2)
            return error(8);
        msg->data[off++] = ((p->state & MenuDim) ? LabelDisabled : 0) |
                           ((p->state & MenuChecked) ? LabelChecked : 0) | (p->sub ? LabelSub : 0) |
                           ((p->kind & MenuSeparator) ? LabelDivider : 0) |
                           ((p->kind & MenuRadio) ? LabelRadio : 0) |
                           ((p->state & MenuDefault) ? LabelDefault : 0);
        unsigned len = off++;
        for (unsigned j = 0; j < p->length; j += 2) {
            u16 c = decode(p->text + j, 2);
            if (c == '\t' && !m->popup)
                break;
            if (c == '&' && j + 2 < p->length) {
                j += 2;
                c = decode(p->text + j, 2);
            }
            if ((off - len - 1) / 2 >= LabelUnits)
                return error(206);
            if (off > FileBytes - 2)
                return error(8);
            encode(msg->data + off, 2, c);
            off += 2;
        }
        msg->data[len] = (off - len - 1) / 2;
    }
    msg->n = off;
    return 1;
}
static MenuLabels current_bar;
typedef struct {
    u64 token;
    unsigned selected;
} TrackedPane;
static struct {
    u64 hwnd, handle, pressed;
    unsigned index, depth, down, opening;
    u32 cycle, anchor, flags;
    TrackedPane panes[DropDepth];
    MenuPath drawn;
} bar_session;
static u64 end_bar(int execute);

static int publish_bar(u64 handle) {
    Message msg = {.op = SetWindowBar, .value = window.hwnd, .a = !!handle};
    MenuLabels next = {0};
    if (handle) {
        if (!attachable_bar(handle) || !pack_labels(&msg, app_menu(handle)))
            return 0;
        if (!unpack_labels(&next, msg.data, msg.n))
            return error(50);
    }
    if (!rpc(&msg))
        return 0;
    if (handle)
        app_menu(handle)->measured = 1;
    current_bar = next;
    window.control = handle;
    window.box = drawable_box(&window, window.outer);
    return 1;
}
static u64 set_app_bar(u64 hwnd, u64 handle) {
    if (!hwnd || hwnd != window.hwnd)
        return error(1400);
    if (window.owner != running || busy_display(&window) || window.destroying || window.moving)
        return error(170);
    if (bar_session.hwnd) {
        end_bar(0);
        if (window.hwnd != hwnd || bar_session.hwnd)
            return error(170);
    }
    PopupBox before = window.box;
    if (!publish_bar(handle))
        return 0;
    if (window.shown)
        expose_window(&window);
    if (before.h != window.box.h && !window.initial_layout) {
        call_window(WmSize, window.style & MaximizedStyle ? 2 : 0,
                    pair16(window.box.w, window.box.h));
        if (hwnd == window.hwnd)
            call_window(WmMove, 0, pair16(window.box.x, window.box.y));
    }
    if (handle)
        last_error = 0;
    return 1;
}
static void release_app_bar(void) {
    AppMenu *m = app_menu(window.control);
    window.control = 0;
    memset(&current_bar, 0, sizeof current_bar);
    memset(&bar_session, 0, sizeof bar_session);
    if (m)
        free_menu_tree(m);
}
