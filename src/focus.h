// A thread's active and focused windows need not be the desktop foreground.
// Each client can currently own just one top-level window.
enum { WmActivate = 6, WmSetFocus = 7, WmKillFocus = 8, WmNcActivate = 0x86 };
static void publish_focus(void) {
    Message req = {
        .op = PublishFocus, .value = window.hwnd, .a = window.active | (!!window.focused << 1)};
    if (!rpc(&req))
        fail("cannot publish focus", window.hwnd);
    window.front = req.b;
}
static u64 capture_window, focus_sequence;
// WM_IME_SETCONTEXT follows the focus of the window. A detached HIMC
// still receives the notification. ImmDisableIME applies to the thread.
static void notify_context(GuestWindow *w, int active) {
    if (w && !(ime_disabled & (1u << w->owner)))
        call_target(w, ImeSetContext, active, ImeShowAll);
}
// Publish the new logical target before dispatch. A focus callback may
// destroy either window or redirect focus to a third window.
static void assign_focus(u64 hwnd, int after_activation) {
    u64 previous = window.focused;
    if (!window.hwnd || (previous == hwnd && !after_activation))
        return;
    if (hwnd && !local_window(hwnd))
        return;
    if (hwnd) {
        // An application can supply a composition for a nonfocused HWND.
        // Do not redirect it to the new target, even when both share an HIMC.
        for (unsigned slot = 0; slot <= ImeLimit; ++slot) {
            ImeState *ic = ime_slot(window.owner, slot);
            if (ic && ic->raw && ic->owner == window.owner && ic->target != hwnd &&
                !held_message(ic->target) && !ime_end(ic, 0))
                fail("IME focus change queue full", hwnd);
        }
    }
    window.focused = hwnd;
    u64 sequence = ++focus_sequence;
    publish_focus();
    GuestWindow *old = local_window(previous);
    if (old) {
        call_target(old, WmKillFocus, hwnd, 0);
        // A nested SetFocus may redirect the target. Finish the old
        // window's notification pair if that HWND still exists.
        notify_context(local_window(previous), 0);
    }
    if (sequence != focus_sequence || !hwnd || window.focused != hwnd)
        return;
    notify_context(local_window(hwnd), 1);
    // After activation has started, finish this pair too. The nested
    // call owns the logical focus. Do not publish it again here.
    GuestWindow *next = local_window(hwnd);
    if (next)
        call_target(next, WmSetFocus, previous, 0);
}
static void move_focus(u64 hwnd) {
    assign_focus(hwnd, 0);
}
static void focus_change(int enabled) {
    move_focus(enabled ? window.hwnd : 0);
}
static int input_enabled(GuestWindow *target) {
    while (target) {
        if (target->disabled || target->destroying)
            return 0;
        if (!target->parent)
            return 1;
        target = local_window(target->parent);
    }
    return 0;
}
// During WM_INITDIALOG the owner is already disabled, but neither
// activation nor keyboard focus has necessarily moved. Only an actual
// activation transfers them. EndDialog during initialization may skip it.
static GuestWindow *initial_owner;
static int owner_handoff;
static u32 refresh_controls;
static GuestWindow *notification_parent(GuestWindow *child) {
    if (owner_handoff && suspended_child(child->hwnd))
        return child->parent == modal_owner ? initial_owner : suspended_child(child->parent);
    return local_window(child->parent);
}
static void transfer_activation(u64 next) {
    GuestWindow *root = initial_owner;
    if (owner_handoff || !root || root->hwnd != modal_owner)
        fail("invalid modal activation transition", next);
    owner_handoff = 1;
    if (root->active) {
        if (!call_target(root, WmNcActivate, 0, next))
            fail("owner refused modal deactivation", root->hwnd);
        call_target(root, WmActivate, 0, next);
        root->active = 0;
    }
    u64 previous = root->focused;
    root->focused = 0;
    if (previous) {
        GuestWindow *old = previous == root->hwnd ? root : suspended_child(previous);
        if (!old)
            fail("invalid suspended focus", previous);
        call_target(old, WmKillFocus, next, 0);
        if (old->hwnd == previous)
            notify_context(old, 0);
    }
    initial_owner = 0;
    owner_handoff = 0;
}
static void activate_popup(unsigned mode) {
    u64 hwnd = window.hwnd;
    if (!hwnd || !!mode == window.active)
        return;
    if (mode && initial_owner)
        transfer_activation(hwnd);
    if (hwnd != window.hwnd)
        return;
    if (!mode && !call_window(WmNcActivate, 0, 0))
        return;
    if (hwnd != window.hwnd)
        return;
    if (mode) {
        window.active = 1;
        publish_focus();
        call_window(WmNcActivate, window.front, 0);
        if (hwnd == window.hwnd && window.active)
            call_window(WmActivate, mode | ((window.style & MinimizedStyle) ? 0x10000u : 0), 0);
    } else {
        call_window(WmActivate, 0, 0);
        if (hwnd == window.hwnd) {
            window.active = 0;
            if (window.focused)
                focus_change(0);
            else
                publish_focus();
        }
    }
}
static u64 focus_api(unsigned id, u64 hwnd) {
    int ours = window.hwnd && window.owner == running;
    int focus = id == ApiGetFocus || id == ApiSetFocus;
    u64 previous = !ours ? 0 : focus ? window.focused : window.active ? window.hwnd : 0;
    if (initial_owner && initial_owner->owner == running) {
        previous = focus ? initial_owner->focused : initial_owner->active ? modal_owner : 0;
        if (owner_handoff && (id == ApiSetFocus || id == ApiSetActiveWindow))
            return error(170);
    }
    if (id == ApiGetFocus || id == ApiGetActiveWindow)
        return previous;
    GuestWindow *w = local_window(hwnd);
    if (hwnd && (!ours || !w))
        return error(1400);
    if (hwnd && !input_enabled(w))
        return error(87);
    if (ours) {
        if (!focus && w && w->parent)
            return previous;
        if (!focus && !hwnd && !window.front)
            return 0;
        int activating = focus && hwnd && !window.active && previous != hwnd;
        if (hwnd || !focus)
            activate_popup(!!hwnd);
        if (focus && w && w->hwnd == hwnd && w->parent)
            previous = window.focused;
        // DefWindowProc(WM_ACTIVATE) can already have focused the root
        // during SetFocus. Complete the original request as a second
        // transition. A later SetFocus on the focused window is silent.
        if (focus && (!hwnd || (w->hwnd == hwnd && input_enabled(w)))) {
            int previous_local = local_window(previous) != 0;
            assign_focus(hwnd, activating && hwnd == window.hwnd);
            // WM_KILLFOCUS can synchronously destroy the old window.
            // The suspended owner of a modal dialog has its own tree.
            if (previous_local && !local_window(previous))
                return 0;
        }
    }
    return previous;
}
static u64 gui_thread(unsigned id, u64 out) {
    if (!out || load(out, 4) != 72)
        return error(87);
    unsigned flags = 0;
    u8 box[CaretBytes];
    u32 caret = 0, visible = 0;
    u64 hwnd = 0;
    if (initial_owner && id == thread_id(initial_owner->owner)) {
        hwnd = initial_owner->hwnd;
        flags = initial_owner->active | (!!initial_owner->focused << 1);
    } else if (id != thread_id(running) || (window.hwnd && running == window.owner)) {
        Message m = {.op = ReadGuiThread, .a = id, .c = 1};
        hwnd = rpc(&m);
        if (!hwnd)
            return 0;
        flags = m.b;
        if (m.n == CaretBytes) {
            caret = m.a;
            visible = m.c;
            memcpy(box, m.data, CaretBytes);
        }
    }
    u8 *p = access_at(out, 72, W);
    memset(p + 4, 0, 68);
    if (caret) {
        encode(p + 4, 4, visible);
        encode(p + 48, 8, caret);
        memcpy(p + 56, box, CaretBytes);
    }
    if (flags & 1)
        encode(p + 8, 8, hwnd);
    if (flags & 2)
        encode(p + 16, 8,
               hwnd == window.hwnd                    ? window.focused
               : initial_owner && hwnd == modal_owner ? initial_owner->focused
                                                      : hwnd);
    if (hwnd == window.hwnd && hwnd)
        encode(p + 24, 8, capture_window);
    else if (flags & 4)
        encode(p + 24, 8, hwnd);
    return 1;
}
enum { WmMouseActivate = 0x21, WmNcHitTest = 0x84 };
static void foreground_activation(int click) {
    if (!window.active)
        activate_popup(click ? 2 : 1);
    else if (!window.front) {
        window.front = 1;
        call_window(WmNcActivate, 1, 0);
    }
}
// A selection may have gone stale while the thread was not pumping.
// Never use an old notification to ask the broker to change the order.
static void receive_selection(u64 hwnd, unsigned action) {
    if (!workspace || !hwnd || window.hwnd != hwnd || !window.shown || window.disabled)
        return;
    Message m = {.op = ReadGuiThread};
    if (rpc(&m) != hwnd)
        return;
    int parked = !!(window.style & MinimizedStyle);
    if (!parked)
        foreground_activation(0);
    if (window.hwnd != hwnd || !window.shown || window.disabled)
        return;
    if (action || parked) {
        unsigned command = action == RequestMenu       ? SystemKeyMenu
                           : action == RequestMinimize ? SystemMinimize
                           : action == RequestMaximize ? SystemMaximize
                                                       : SystemRestore;
        // Let the owning application handle WM_SYSCOMMAND. A callback
        // can override it, change the Z order or destroy the popup.
        call_window(WmSystemCommand, command, action == RequestMenu ? 32 : 0);
        if (parked && window.hwnd == hwnd && (window.style & MinimizedStyle))
            publish_focus();
    }
}
static int bring_forward(u64 hwnd, int *denied_click) {
    int click = denied_click != 0;
    int peer = hwnd != window.hwnd;
    if (!hwnd || running != window.owner || (peer && (click || !workspace || !child_mode)))
        return error(1400);
    Message m = {.op = PromotePopup, .a = click, .value = hwnd};
    if (!rpc(&m)) {
        if (click && m.error == 5)
            *denied_click = 1;
        return 0;
    }
    if (peer)
        return 1; // Activation is dispatched by the target queue.
    foreground_activation(click);
    return window.hwnd == hwnd && window.active && window.front;
}
// Defer hit activation until WM_MOUSEACTIVATE has decided both activation
// and whether the initiating button press should be put in the queue.
static int mouse_activate(GuestWindow *w, u32 message, u32 point, int known_hit) {
    u64 target = w->hwnd;
    u64 h = window.hwnd;
    if (window.active && window.front)
        return 1;
    int hit = known_hit ? known_hit : (int)call_target(w, WmNcHitTest, 0, point);
    if (window.hwnd != h || w->hwnd != target)
        return 0;
    if (hit != HitClient && !known_hit)
        fail("unsupported non-client hit", hit);
    u32 decision = call_target(w, WmMouseActivate, h, pair16(hit, message));
    if (window.hwnd != h || w->hwnd != target)
        return 0;
    if (decision < 1 || decision > 4)
        fail("WM_MOUSEACTIVATE result", decision);
    if (decision <= 2) {
        // A client press belongs to this queue even if its separate
        // permission to change the foreground expired during the callback.
        // Keep the eat decision, and never replay a non-client command.
        int denied = 0;
        if (!bring_forward(h, &denied) && !(denied && hit == HitClient))
            return 0;
    }
    return decision == 1 || decision == 3;
}

// The mouse point given to each ancestor is relative to its own client
// origin, unlike WM_MOUSEWHEEL, which always carries screen coordinates.
static int notify_press(GuestWindow *target, u32 button, u32 point) {
    u64 id = target->hwnd;
    for (GuestWindow *w = target; w->parent;) {
        if (w->extended & SkipParentNotice)
            break;
        w = local_window(w->parent);
        call_target(w, WmParentNotice, button, local_point(w, point));
        if (target->hwnd != id)
            return 0;
    }
    return 1;
}
static GuestWindow *combo_target(u32 message, u32 point);
static GuestWindow *target_input(u32 message, u32 point, int *outside) {
    int click = message == 0x201 || message == 0x204;
    if (message == 0x1f) {
        if (capture_window)
            return local_window(capture_window);
        GuestWindow *open = combo_target(message, point);
        return open ? open : &window;
    }
    if (message < 0x200 || message == WmWheel)
        return window.focused ? local_window(window.focused) : &window;
    if (capture_window)
        return local_window(capture_window);
    GuestWindow *menu = combo_target(message, point);
    if (menu)
        return menu;
    if (!window.hwnd)
        return 0;
    int hit = 0;
    GuestWindow *target = deepest_client(point & 65535, point >> 16);
    if (target == &window && framed_style(guest_frame(&window))) {
        u64 owner = window.hwnd;
        hit = call_window(WmNcHitTest, 0, point);
        if (owner != window.hwnd || hit == HitNowhere)
            return 0;
        if (hit < HitClient || hit > HitClose)
            fail("unsupported frame hit", hit);
        if (hit != HitClient)
            *outside = hit;
    }
    u64 hwnd = target->hwnd;
    if (!click)
        return target;
    if (target->parent && !notify_press(target, message, point))
        return 0;
    if (workspace && !mouse_activate(target, message, point, hit))
        return 0;
    if (target->hwnd != hwnd || !input_enabled(target))
        return 0;
    return capture_window ? local_window(capture_window) : target;
}
