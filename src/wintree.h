// The broker knows the popup. Its descendants are local to the same guest
// process and UI thread, with no native handles or host window system calls.
enum {
    ChildDepth = 6,
    ImeLimit = 8,
    ImeDetached = ImeLimit + 1,
    ChildStyle = 0x40000000,
    VisibleStyle = 0x10000000,
    MinimizedStyle = 0x20000000,
    MaximizedStyle = 0x01000000,
    DisabledStyle = 0x08000000,
    SkipParentNotice = 4,
    TabStyle = 0x10000,
    GroupStyle = 0x20000,
    WmParentNotice = 0x210
};
typedef struct {
    u64 proc, instance, hwnd, user_data;
    u64 parent, control;
    u32 style, extended;
    WindowClass *klass;
    unsigned extra_bytes;
    u8 extra[WindowExtraLimit];
    PopupBox box, outer;
    SavedPlacement saved;
    int minimized_active, initial_layout;
    int moving, disabled;
    unsigned button_state;
    int pressing, clicking;
    int active, front;
    u64 focused;
    u16 title[64];
    unsigned owner, ime_slot, ansi;
    u16 ime_refs[ImeLimit + 1];
    int shown, destroying, unlinked;
    ContextDC dc;
    int painting, erase, background_due, incoming;
    u64 update;
} GuestWindow;
static GuestWindow window, children[ChildLimit];
static FrameStyle guest_frame(const GuestWindow *w) {
    // Dialog-specific style flags do not belong on the frame wire.
    u32 style = w->style & ~(MinimizedStyle | MaximizedStyle), extended = w->extended;
    if (w->klass && w->klass->kind == DialogClass) {
        style &= ~65535u;
        extended &= ~0x10000u;
    }
    return (FrameStyle){style, extended, !w->parent && !!w->control};
}
static PopupBox window_extent(const GuestWindow *w) {
    return w->parent ? w->box : w->outer;
}
static PopupBox drawable_box(const GuestWindow *w, PopupBox outer) {
    return w->parent || (w->style & MinimizedStyle) ? outer : client_box(outer, guest_frame(w));
}
// Each list of siblings is the same-parent subsequence of child_order.
// Reuse storage, but never a handle. A delayed callback can only identify
// the instance from which it originated.
static u8 child_order[ChildLimit];
static unsigned child_count, child_serial;
static int active_destruction;
static u64 modal_owner;
static u32 reserved_children;
_Static_assert(ChildLimit <= 32, "broker child view mask");

static GuestWindow *suspended_child(u64 hwnd) {
    if (hwnd - ChildBase >= ChildSpan)
        return 0;
    unsigned i = (hwnd - ChildBase) % ChildLimit;
    return (reserved_children & (1u << i)) && children[i].hwnd == hwnd ? children + i : 0;
}
static int held_message(u64 hwnd) {
    return modal_owner && (hwnd == modal_owner || suspended_child(hwnd));
}

static GuestWindow *child_by_id(u64 hwnd) {
    if (hwnd - ChildBase >= ChildSpan)
        return 0;
    GuestWindow *c = children + (hwnd - ChildBase) % ChildLimit;
    return c->hwnd == hwnd && !suspended_child(hwnd) ? c : 0;
}
static GuestWindow *local_window(u64 hwnd) {
    return hwnd && hwnd == window.hwnd ? &window : child_by_id(hwnd);
}
static GuestWindow *ordered_child(unsigned i) {
    return children + child_order[i];
}
static int child_of(u64 parent, u64 hwnd) {
    if (!parent || !hwnd || parent == hwnd)
        return 0;
    for (GuestWindow *w = child_by_id(hwnd); w; w = child_by_id(w->parent))
        if (w->parent == parent)
            return 1;
    return 0;
}
static int screen_box(GuestWindow *c, PopupBox *box) {
    *box = c->box;
    int shown = c->shown;
    for (; c->parent;) {
        c = local_window(c->parent);
        if (!c)
            fail("lost window parent", 0);
        box->x += c->box.x;
        box->y += c->box.y;
        shown &= c->shown;
    }
    return shown;
}
static int has_depth(GuestWindow *parent) {
    unsigned depth = 1;
    while (parent->parent) {
        parent = local_window(parent->parent);
        if (!parent || ++depth > ChildDepth)
            return 0;
    }
    return 1;
}
static GuestWindow *new_child(GuestWindow *parent, unsigned client) {
    // Child HWNDs are partitioned across desktop clients only. The
    // headless deferred-program worker has no window namespace.
    _Static_assert(ChildSpan % (ClientLimit * ChildLimit) == 0, "complete HWND generations");
    if (child_count == ChildLimit || child_serial >= ChildSpan / (ClientLimit * ChildLimit) ||
        client >= ClientLimit || !has_depth(parent)) {
        error(8);
        return 0;
    }
    unsigned slot = 0;
    while (slot < ChildLimit && children[slot].hwnd)
        slot++;
    if (slot == ChildLimit) {
        error(8);
        return 0;
    }
    GuestWindow *c = children + slot;
    memset(c, 0, sizeof *c);
    c->hwnd = ChildBase + (ClientLimit * child_serial++ + client) * ChildLimit + slot;
    c->parent = parent->hwnd;
    child_order[child_count++] = slot;
    return c;
}
static unsigned child_window_index(u64 hwnd) {
    for (unsigned i = 0; i < child_count; i++)
        if (ordered_child(i)->hwnd == hwnd)
            return i;
    return child_count;
}
static void retire_child(GuestWindow *c) {
    unsigned i = child_window_index(c->hwnd);
    if (i == child_count)
        fail("unlisted child", c->hwnd);
    memmove(child_order + i, child_order + i + 1, child_count - 1 - i);
    child_count--;
    c->klass->windows--;
    c->hwnd = 0;
}
static int order_child(GuestWindow *c, u64 after) {
    if (after == c->hwnd)
        return 1;
    unsigned from = child_window_index(c->hwnd), to = 0;
    if (after == 1)
        to = child_count;
    else if (after) {
        GuestWindow *sibling = child_by_id(after);
        if (!sibling || sibling->parent != c->parent)
            return error(1400);
        to = child_window_index(after) + 1;
    }
    if (from == child_count || to > child_count)
        fail("child order", after);
    u8 slot = child_order[from];
    if (to > from) {
        to--;
        memmove(child_order + from, child_order + from + 1, to - from);
    } else
        memmove(child_order + to + 1, child_order + to, from - to);
    child_order[to] = slot;
    return 1;
}
static u64 child_relation(GuestWindow *w, unsigned which) {
    if (which == 4)
        return 0;
    if (which > 5)
        return error(87);
    u64 relation = which == 5 ? w->hwnd : w->parent, previous = 0;
    int next = 0;
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *c = ordered_child(i);
        if (c->unlinked || c->parent != relation)
            continue;
        if (!which || which == 5 || next)
            return c->hwnd;
        if (c == w) {
            if (which == 3)
                return previous;
            if (which == 2)
                next = 1;
        }
        previous = c->hwnd;
    }
    return which == 1 ? previous : 0;
}
static GuestWindow *child_control(u64 parent, u32 id) {
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *c = ordered_child(i);
        if (!c->unlinked && c->parent == parent && (u32)c->control == id)
            return c;
    }
    return 0;
}
static u64 child_at(GuestWindow *parent, u64 coords, u32 flags, int input) {
    int x = (int)coords, y = (int)(coords >> 32);
    if ((u32)x >= parent->box.w || (u32)y >= parent->box.h)
        return 0;
    if (flags & ~7u)
        return error(87);
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *c = ordered_child(i);
        if (c->unlinked || c->parent != parent->hwnd || ((flags & 1) && !c->shown) ||
            ((flags & 2) && c->disabled) || ((flags & 4) && (c->extended & 0x20)))
            continue;
        // ChildWindowFromPoint includes transparent controls. Dispatch
        // searches behind static labels and group boxes in this thread.
        if (input && ((c->klass->kind == StaticClass && !(c->style & 0x100)) ||
                      (c->klass->kind == ButtonClass && (c->style & 15) == 7)))
            continue;
        if ((u32)x - (u32)c->box.x < c->box.w && (u32)y - (u32)c->box.y < c->box.h)
            return c->hwnd;
    }
    return parent->hwnd;
}
static u64 child_point(GuestWindow *parent, u64 coords, u32 flags) {
    return child_at(parent, coords, flags, 0);
}
// Snapshot identities in pre-order. A callback may add, reorder or remove
// windows. Never hold a slot pointer across the callback.
static unsigned collect_descendants(u64 parent, u64 *ids, unsigned n) {
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *child = ordered_child(i);
        if (!child->unlinked && child->parent == parent) {
            if (n == ChildLimit)
                fail("descendant traversal", parent);
            ids[n++] = child->hwnd;
            n = collect_descendants(child->hwnd, ids, n);
        }
    }
    return n;
}
// A window's dirty rectangle and its drawable part can differ, especially
// when an ancestor is hidden or extends beyond the monitor.
typedef struct {
    int left, top, right, bottom;
} ClientRect;
static int intersect_client(ClientRect *d, int left, int top, int right, int bottom) {
    if (d->left < left)
        d->left = left;
    if (d->top < top)
        d->top = top;
    if (d->right > right)
        d->right = right;
    if (d->bottom > bottom)
        d->bottom = bottom;
    return d->left < d->right && d->top < d->bottom;
}
static ClientRect client_rect(GuestWindow *w) {
    return (ClientRect){0, 0, w->box.w, w->box.h};
}
static int client_clip(GuestWindow *w, ClientRect *region, int monitor) {
    int x = 0, y = 0;
    for (;;) {
        if (!w->shown || !intersect_client(region, -x, -y, (int)w->box.w - x, (int)w->box.h - y))
            return 0;
        x += w->box.x;
        y += w->box.y;
        if (!w->parent)
            break;
        w = local_window(w->parent);
        if (!w)
            fail("missing clip ancestor", 0);
    }
    return !monitor || intersect_client(region, -x, -y, ScreenWidth - x, ScreenHeight - y);
}
static int busy_display(GuestWindow *w) {
    if (w->dc.id)
        return 1;
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *c = ordered_child(i);
        if (c->dc.id && child_of(w->hwnd, c->hwnd))
            return 1;
    }
    return 0;
}

// Descend only through visible, enabled client rectangles. The broker has
// already determined which process owns the top-level window at this point.
static GuestWindow *deepest_client(int x, int y) {
    GuestWindow *w = &window;
    while (child_count) {
        x -= w->box.x;
        y -= w->box.y;
        u64 id = child_at(w, (u32)x | ((u64)(u32)y << 32), 3, 1);
        if (!id || id == w->hwnd)
            break;
        w = child_by_id(id);
    }
    return w;
}
static u32 local_point(GuestWindow *w, u32 point) {
    PopupBox box;
    screen_box(w, &box);
    return pair16((point & 65535) - box.x, (point >> 16) - box.y);
}
