// Top-level windows. Screen positions are signed, but arithmetic
// on POINT fields must wrap at 32 bits on both guest architectures.
enum {
    WmMove = 3,
    WmSize = 5,
    WmMinMaxInfo = 36,
    WmChanging = 0x46,
    WmChanged = 0x47,
    WmNcCalc = 0x83,
    NoSize = 1,
    NoMove = 2,
    NoOrder = 4,
    NoDraw = 8,
    NoActivate = 16,
    NoOwnerOrder = 0x200,
    NoChanging = 0x400,
    NoClientSize = 0x800,
    NoClientMove = 0x1000
};
static int inspect_box(u64 hwnd, PopupBox *box, unsigned *visible, int client) {
    if (hwnd == DesktopHandle) {
        *box = (PopupBox){0, 0, ScreenWidth, ScreenHeight};
        *visible = PopupVisible;
        return 1;
    }
    if (hwnd && hwnd == window.hwnd) {
        *box = client ? window.box : window.outer;
        *visible = window.shown | (window.disabled << 1) |
                   (window.style & MinimizedStyle ? PopupIconic : 0) |
                   (window.style & MaximizedStyle ? PopupZoomed : 0);
        return 1;
    }
    GuestWindow *child = child_by_id(hwnd);
    if (child) {
        *visible = screen_box(child, box) | (child->disabled << 1);
        return 1;
    }
    Message req = {.op = InspectPopup, .value = hwnd, .a = client ? 2 : 0};
    if (!rpc(&req))
        return 0;
    *box = popup_box(req.a, req.b);
    *visible = req.c;
    return 1;
}
static int inspect_popup(u64 hwnd, PopupBox *box, unsigned *visible) {
    return inspect_box(hwnd, box, visible, 0);
}
static int publish_saved(void) {
    Message req = {.op = SavePlacement, .value = window.hwnd, .n = SavedBytes};
    pack_placement(req.data, window.saved);
    return !!rpc(&req);
}
static int commit_box(PopupBox box, int shown, unsigned order) {
    Message req = {.op = MovePopup,
                   .value = window.hwnd,
                   .a = pair16(box.x, box.y),
                   .b = pair16(box.w, box.h),
                   .c = shown | (window.disabled << 1) | order |
                        ((window.style & MinimizedStyle) ? PopupIconic : 0) |
                        ((window.style & MaximizedStyle) ? PopupZoomed : 0)};
    req.n = SavedBytes;
    pack_placement(req.data, window.saved);
    if (!rpc(&req))
        return 0;
    if (!(window.style & (MaximizedStyle | MinimizedStyle)))
        window.saved.normal_box = box;
    window.outer = box;
    window.box = drawable_box(&window, box);
    window.shown = shown;
    return 1;
}
// The server has accepted the placement. Publish the matching local
// geometry and show state before entering any application code.
static void notify_box(unsigned order, int restoring) {
    int shown = window.shown;
    int parked = !!(window.style & MinimizedStyle);
    if (shown && (order & ActivatePopup) && !window.disabled) {
        u64 hwnd = window.hwnd;
        int active = window.active;
        activate_popup(1);
        if (window.hwnd != hwnd)
            return;
        if (parked && window.focused)
            focus_change(0);
        else if (restoring && active && !window.focused)
            focus_change(1);
    } else if ((!shown || parked) && window.active && window.front)
        activate_popup(0);
    // A background thread can retain its own active window through
    // minimization even though the client area loses keyboard focus.
    else if ((!shown || parked) && window.focused)
        focus_change(0);
}
static int submit_box(PopupBox box, int shown, unsigned order) {
    u64 hwnd = window.hwnd;
    if (!commit_box(box, shown, order))
        return 0;
    notify_box(order, 0);
    return window.hwnd == hwnd ? 1 : error(1400);
}
static void write_box(u64 addr, PopupBox box) {
    u8 *p = access_at(addr, 16, W);
    encode(p, 4, box.x);
    encode(p + 4, 4, box.y);
    encode(p + 8, 4, box.x + box.w);
    encode(p + 12, 4, box.y + box.h);
}
static u64 map_points(u64 source, u64 dest, u64 addr, u32 count, int boolean) {
    unsigned shown;
    PopupBox from = {0}, to = {0};
    if ((source && !inspect_box(source, &from, &shown, 1)) ||
        (dest && !inspect_box(dest, &to, &shown, 1)))
        return 0;
    if (!addr || !count || count > 4096)
        return error(87);
    u8 *p = access_at(addr, 8 * count, R | W);
    u32 dx = from.x - to.x, dy = from.y - to.y;
    for (unsigned i = 0; i < count; i++, p += 8) {
        encode(p, 4, (u32)decode(p, 4) + dx);
        encode(p + 4, 4, (u32)decode(p + 4, 4) + dy);
    }
    return boolean ? 1 : pair16(dx, dy);
}
static u64 popup_owner(u64 hwnd) {
    if (hwnd == window.hwnd)
        return modal_owner;
    if (hwnd == DesktopHandle || hwnd == modal_owner)
        return 0;
    Message req = {.op = RelatedPopup, .value = hwnd, .a = 4};
    return rpc(&req);
}
static u64 popup_query(unsigned id, const u64 *a) {
    PopupBox box;
    unsigned shown;
    if (!inspect_box(a[0], &box, &shown, id == ApiGetClientRect))
        return 0;
    switch (id) {
    case ApiGetClientRect:
        box.x = box.y = 0;
        if (shown & PopupIconic)
            box.w = box.h = 0;
        // fall through
    case ApiGetWindowRect:
        if (!a[1])
            return error(87);
        write_box(a[1], box);
        return 1;
    case ApiGetParent: {
        GuestWindow *child = child_by_id(a[0]);
        return child ? child->parent : popup_owner(a[0]);
    }
    case ApiGetAncestor: {
        GuestWindow *child = child_by_id(a[0]);
        if ((u32)a[1] == 2 || (u32)a[1] == 3) {
            u64 root = child ? window.hwnd : a[0];
            u64 owner = (u32)a[1] == 3 ? popup_owner(root) : 0;
            return owner ? owner : root;
        }
        if ((u32)a[1] == 1)
            return child ? child->parent : a[0] == DesktopHandle ? 0 : DesktopHandle;
        return error(87);
    }
    case ApiIsWindowVisible:
        return shown & PopupVisible;
    case ApiIsWindowEnabled:
        return !(shown & PopupDisabled);
    default:
        fail("unknown popup query", id);
    }
}
static u32 current_style(const GuestWindow *w) {
    return w->style | (w->disabled ? DisabledStyle : 0) | (w->shown ? VisibleStyle : 0);
}
static u64 window_property(GuestWindow *w, unsigned id, const u64 *a, unsigned ansi) {
    int write = id == ApiSetWindowLongPtrW || id == ApiSetWindowLongW;
    int wide = id == ApiGetWindowLongPtrW || id == ApiSetWindowLongPtrW;
    int key = (int)a[1];
    if (write && w->klass->kind == DialogClass && key >= 0 && key < 16 &&
        (unsigned)key + (wide ? 8 : 4) > 8) {
        // Never let a partial or unaligned write install an unchecked
        // DLGPROC, even if it starts in the result slot.
        if (key != 8 || !wide)
            return error(1413);
        if (a[2] && !window_callback(a[2]))
            return 0;
    }
    if (key >= 0)
        return extra_value(w->extra, w->extra_bytes, key, wide ? 8 : 4, write, a[2]);
    if (write && key != -21 && key != -4 && key != -12)
        return error(50);
    u64 value;
    switch (key) {
    case -4:
        if (!wide)
            return error(1413);
        if (!write)
            return visible_procedure(w->proc, w->ansi, ansi, WindowQuery);
        {
            WindowProcedure next;
            if (!resolve_procedure(a[2], ansi, &next))
                return 0;
            if (control_procedure(next.address) && w->klass->proc != next.address)
                return error(87);
            value = visible_procedure(w->proc, w->ansi, ansi, WindowQuery);
            if (!value)
                return 0;
            if (w == &window && next.ansi != w->ansi) {
                Message req = {.op = PublishEncoding, .value = w->hwnd, .a = next.ansi};
                if (!rpc(&req))
                    return 0;
            }
            w->proc = next.address;
            w->ansi = next.ansi;
        }
        break;
    case -6:
        value = w->instance;
        break;
    case -8:
        value = w->parent ? w->parent : modal_owner;
        break;
    case -12:
        value = w->control;
        if (write) {
            if (!w->parent)
                return error(50);
            w->control = wide ? a[2] : (u32)a[2];
        }
        break;
    case -20:
        value = w->extended;
        break;
    case -16:
        value = current_style(w);
        break;
    case -21:
        value = w->user_data;
        if (write)
            w->user_data = wide ? a[2] : (u32)a[2];
        break;
    default:
        return error(1413);
    }
    return wide ? value : (u32)value;
}
static int is_client_box(u64 addr, PopupBox box) {
    return (int)load(addr, 4) == box.x && (int)load(addr + 4, 4) == box.y &&
           load(addr + 8, 4) == (u32)box.x + box.w && load(addr + 12, 4) == (u32)box.y + box.h;
}
static u64 position_changed(GuestWindow *w, u64 p) {
    u64 hwnd = w->hwnd;
    u32 flags = load(p + 32, 4);
    PopupBox box = w->box;
    if (w->shown && w->style & (MinimizedStyle | MaximizedStyle))
        w->initial_layout = 0;
    if (w->initial_layout && w->shown) {
        w->initial_layout = 0;
        call_target(w, WmSize, 0, pair16(box.w, box.h));
        if (w->hwnd == hwnd)
            call_target(w, WmMove, 0, pair16(box.x, box.y));
        return 0;
    }
    if (!(flags & NoClientMove))
        call_target(w, WmMove, 0, pair16(box.x, box.y));
    if (w->hwnd == hwnd && !(flags & NoClientSize))
        call_target(w, WmSize,
                    w->style & MinimizedStyle   ? 1
                    : w->style & MaximizedStyle ? 2
                                                : 0,
                    w->style & MinimizedStyle ? 0 : pair16(box.w, box.h));
    return 0;
}
static void write_position(u64 hwnd, u64 addr, u64 after, PopupBox box, unsigned flags) {
    u8 *p = access_at(addr, 40, W);
    encode(p, 8, hwnd);
    encode(p + 8, 8, after);
    encode(p + 16, 4, box.x);
    encode(p + 20, 4, box.y);
    encode(p + 24, 4, box.w);
    encode(p + 28, 4, box.h);
    encode(p + 32, 4, flags);
    encode(p + 36, 4, 0);
}
static int adjust_position(GuestWindow *w, u64 after, PopupBox desired, u32 flags) {
    u64 hwnd = w->hwnd;
    PopupBox old = window_extent(w);
    const u32 supported =
        NoSize | NoMove | NoOrder | NoDraw | NoActivate | NoOwnerOrder | NoChanging;
    if ((flags & ~supported) || (!(flags & NoOrder) && after > 1 && !w->parent))
        return error(50);
    // Reserve guest stack space outside both the callback's shadow store
    // and any earlier callback's locals. WINDOWPOS is writable by the app.
    u64 sp = reg[arm ? 31 : 4], pos = (sp - 40) & ~7ul, calc = pos - 56;
    write_position(hwnd, pos, after, desired, flags);
    if (!(flags & NoChanging)) {
        call_target(w, WmChanging, 0, pos);
        if (w->hwnd != hwnd || load(pos, 8) != hwnd)
            return error(1400);
        flags = load(pos + 32, 4);
        after = load(pos + 8, 8);
        if ((flags & ~supported) || (!(flags & NoOrder) && after > 1 && !w->parent))
            return error(50);
        desired = (PopupBox){(int)load(pos + 16, 4), (int)load(pos + 20, 4), load(pos + 24, 4),
                             load(pos + 28, 4)};
    }
    if (flags & NoSize) {
        desired.w = old.w;
        desired.h = old.h;
    }
    if (flags & NoMove) {
        desired.x = old.x;
        desired.y = old.y;
    }
    if (!(w->parent ? valid_box(desired) : valid_outer(desired, guest_frame(w))))
        return error(87);
    if (old.w == desired.w && old.h == desired.h)
        flags |= NoSize | NoClientSize;
    if (old.x == desired.x && old.y == desired.y)
        flags |= NoMove | NoClientMove;
    PopupBox absolute;
    if (!screen_box(w, &absolute))
        flags |= NoDraw;
    if (w->parent && !(flags & NoOrder) &&
        (after == w->hwnd || (!after && !child_relation(w, 3)) ||
         (after == 1 && !child_relation(w, 2)) || (after > 1 && child_relation(w, 3) == after)))
        flags |= NoOrder;
    if ((flags & (NoMove | NoSize | NoOrder)) == (NoMove | NoSize | NoOrder))
        return w->hwnd == hwnd;
    write_position(hwnd, pos, after, desired, flags);
    if (!(flags & NoSize)) {
        write_box(calc, desired);
        write_box(calc + 16, old);
        write_box(calc + 32, w->box);
        save(calc + 48, 8, pos);
        if (call_target(w, WmNcCalc, 1, calc) || !is_client_box(calc, drawable_box(w, desired)))
            return error(50);
        if (w->hwnd != hwnd)
            return error(1400);
    }
    if (busy_display(w))
        return error(170);
    if (w->parent) {
        if (!(flags & NoOrder) && !order_child(w, after))
            return 0;
        relocate_child(w, desired, !(flags & NoDraw));
    } else {
        unsigned order = flags & NoOrder ? 0 : after == 1 ? LowerPopup : RaisePopup;
        if (!(flags & NoActivate) && order != LowerPopup)
            order |= ActivatePopup;
        if (!submit_box(desired, w->shown, order))
            return 0;
        if (!(flags & NoSize)) {
            w->update = w->erase = 0;
            if (!(flags & NoDraw))
                expose_window(&window);
        }
    }
    write_position(hwnd, pos, after, desired, flags);
    call_target(w, WmChanged, 0, pos);
    if (w->hwnd == hwnd && w->parent && !(flags & NoDraw))
        erase_now(local_window(w->parent));
    return 1;
}
static int move_window(GuestWindow *w, unsigned id, const u64 *a) {
    if (w->owner != running)
        return error(5);
    if (w->moving || active_destruction)
        return error(170);
    w->moving = 1;
    int direct = id == ApiMoveWindow;
    const u64 *p = a + (direct ? 1 : 2);
    PopupBox desired = {(int)p[0], (int)p[1], p[2], p[3]};
    u32 flags = direct ? (NoOrder | NoActivate | ((u32)a[5] ? 0 : NoDraw)) : (u32)a[6];
    int ok = adjust_position(w, direct ? 0 : a[1], desired, flags);
    if (w->hwnd != a[0])
        return error(1400);
    w->moving = 0;
    if (!w->parent && ok && direct && (u32)a[5] && w->hwnd == a[0])
        deliver_paints(w);
    if (!w->parent && w->active && ok && direct)
        last_error = 0;
    return ok;
}
#include "show.h"
