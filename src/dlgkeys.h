// Keyboard navigation on the dialog owner's UI thread. A normal application
// window can opt into this processing independently of an RT_DIALOG resource.
enum {
    WantArrows = 1,
    WantTab = 2,
    WantMessage = 4,
    CanSelect = 8,
    DefaultPush = 16,
    OrdinaryPush = 32,
    WantChars = 128,
    StaticCode = 256,
    ButtonCode = 0x2000,
    GetDefaultID = 0x400,
    HasDefaultID = 0x534b
};
static int ansi_key(u32 key, u32 *converted);
static GuestWindow *dialog_member(u64 parent, u64 hwnd) {
    GuestWindow *p = local_window(parent);
    if (!p || p->owner != running || p->destroying)
        return 0;
    GuestWindow *c = local_window(hwnd);
    return c && !c->destroying && !c->unlinked && c->owner == running &&
                   (parent == hwnd || child_of(parent, hwnd))
               ? c
               : 0;
}
static void focus_item(u64 parent, u64 hwnd) {
    GuestWindow *c = dialog_member(parent, hwnd);
    if (!c || (!c->shown && hwnd != parent) || !input_enabled(c))
        return;
    u32 code = call_target(c, WmCode, 0, 0);
    c = dialog_member(parent, hwnd);
    if (!c)
        return;
    if (code & CanSelect)
        call_target(c, 0xb1, 0, 0x7ffffffful);
    if (dialog_member(parent, hwnd)) {
        if (window.focused != hwnd || (code & CanSelect))
            ui_thread_error(0);
        focus_api(ApiSetFocus, hwnd);
    }
}
// WM_GETDLGCODE, DM_GETDEFID and BM_SETSTYLE all reach application
// callbacks. Never keep a control pointer alive across these messages.
static u32 dialog_code(u64 parent, u64 hwnd) {
    GuestWindow *c = dialog_member(parent, hwnd);
    return c ? call_target(c, WmCode, 0, 0) : 0;
}
static u32 default_id(u64 parent) {
    GuestWindow *p = dialog_member(parent, parent);
    u32 reply = p ? call_target(p, GetDefaultID, 0, 0) : 0;
    return (reply >> 16) == HasDefaultID ? (u16)reply : 1;
}
static void dialog_default_style(u64 parent, u64 hwnd, int on) {
    GuestWindow *c = dialog_member(parent, hwnd);
    if (c)
        call_target(c, BmSetStyle, on ? BtnDefault : BtnPush, 1);
}
static void follow_focus(u64 parent, u64 from, u64 to) {
    u32 code = dialog_code(parent, to);
    if (from == to || !dialog_member(parent, to))
        return;
    u32 previous = dialog_code(parent, from);
    if (!dialog_member(parent, to))
        return;
    if ((code | previous) & (DefaultPush | OrdinaryPush)) {
        DialogOrder d = dialog_order(parent, to, 0);
        for (unsigned i = 0; i < d.count; i++) {
            u64 h = d.list[(d.pos + d.count - 1 + i) % d.count];
            if (dialog_code(parent, h) & DefaultPush)
                dialog_default_style(parent, h, 0);
        }
    }
    if (code & OrdinaryPush) {
        dialog_default_style(parent, to, 1);
    } else {
        u32 id = default_id(parent);
        GuestWindow *c = child_control(parent, id);
        u64 h = c ? c->hwnd : 0;
        if (h && (dialog_code(parent, h) & OrdinaryPush))
            dialog_default_style(parent, h, 1);
    }
}
static void navigate_focus(u64 parent, u64 from, u64 to) {
    if (!to || to == parent || !dialog_member(parent, to))
        return;
    focus_item(parent, to);
    if (dialog_member(parent, to))
        follow_focus(parent, from, to);
}
static void dialog_tab(u64 parent, u64 from, int backwards) {
    GuestWindow *p = local_window(parent);
    if (!p)
        return;
    u64 next = next_dialog(p, from, backwards, 0);
    navigate_focus(parent, from, next);
}
static void dialog_arrow(u64 parent, u64 from, u32 key, u64 ptr) {
    GuestWindow *p = local_window(parent);
    if (!p)
        return;
    u64 next = next_dialog(p, from, key < 39, 1);
    GuestWindow *c = dialog_member(parent, next);
    if (!c || next == parent || next == from || !input_enabled(c))
        return;
    u32 code = call_target(c, WmCode, key, ptr);
    c = dialog_member(parent, next);
    if (!c || code & StaticCode)
        return;
    navigate_focus(parent, from, next);
    c = dialog_member(parent, next);
    if (c && (code & RadioCode) && c->klass->kind == ButtonClass && button_kind(c) == BtnAutoRadio)
        call_target(c, BmClick, 1, 0);
}
static void default_item(u64 parent, u64 from, int cancel) {
    GuestWindow *p = local_window(parent);
    if (!p)
        return;
    u32 id = cancel ? 2 : 1;
    if (!cancel) {
        u32 code = dialog_code(parent, from);
        GuestWindow *c = dialog_member(parent, from);
        if (!c)
            return;
        id = c != p && (code & DefaultPush) ? (u32)c->control : default_id(parent);
    }
    p = dialog_member(parent, parent);
    if (!p)
        return;
    GuestWindow *button = child_control(parent, id);
    if (button && !input_enabled(button)) {
        // A disabled default/cancel action normally requests a system beep.
        error(50);
        return;
    }
    call_target(p, WmCommand, id & 65535, button ? button->hwnd : 0);
}
static u32 fold_dialog_key(u32 ch) {
    return ch >= 'a' && ch <= 'z' ? ch - 32 : ch;
}
static int mnemonic_at(const GuestWindow *w, u32 key) {
    if (w->klass->kind == StaticClass && !control_has_prefix(w))
        return 0;
    for (unsigned i = 0; i + 1 < 64 && w->title[i]; i++) {
        if (w->title[i] != '&')
            continue;
        u16 letter = w->title[++i];
        if (letter != '&' && fold_dialog_key(letter) == fold_dialog_key(key))
            return 1;
    }
    return 0;
}
static u64 next_mnemonic(u64 parent, u64 from, u32 key) {
    // Search the current WS_GROUP first, then the entire dialog in
    // creation order. A complete second pass includes the starting HWND.
    for (int group = 1; group >= 0; group--) {
        DialogOrder d = dialog_order(parent, from, group);
        if (group && !d.pos)
            continue;
        for (unsigned i = 0; i + (unsigned)group < d.count; i++) {
            u64 h = d.list[(i + d.pos) % d.count];
            GuestWindow *c = dialog_member(parent, h);
            if (!c || !c->shown || !input_enabled(c))
                continue;
            u32 code = dialog_code(parent, h);
            c = dialog_member(parent, h);
            if (c && (code & (StaticCode | ButtonCode)) && mnemonic_at(c, key))
                return h;
        }
    }
    return 0;
}
static void dialog_shortcut(u64 parent, u64 from, u32 key) {
    if (key <= 32 || key > 65535)
        return;
    u64 h = next_mnemonic(parent, from, key);
    if (!h)
        return;
    u32 code = dialog_code(parent, h);
    GuestWindow *c = dialog_member(parent, h);
    if (!c || !input_enabled(c))
        return;
    if (code & (DefaultPush | OrdinaryPush)) {
        u32 id = c->control;
        GuestWindow *p = dialog_member(parent, parent);
        if (p) {
            ui_thread_error(0);
            call_target(p, WmCommand, (u16)id, h);
        }
        return;
    }
    if (code & StaticCode) {
        GuestWindow *p = dialog_member(parent, parent);
        u64 next = p ? next_dialog(p, h, 0, 0) : 0;
        if (next && !(dialog_code(parent, next) & StaticCode))
            navigate_focus(parent, from, next);
        return;
    }
    if (!(code & ButtonCode))
        return;
    focus_item(parent, h);
    // Competing accelerators move focus without activating either one.
    if (dialog_member(parent, h) && next_mnemonic(parent, h, key) == h) {
        c = dialog_member(parent, h);
        if (c && input_enabled(c))
            call_target(c, BmClick, 1, 0);
    }
    if (dialog_member(parent, h))
        follow_focus(parent, from, h);
}
static u64 navigate_message(u64 parent, u64 ptr) {
    u64 hwnd = load(ptr, 8);
    GuestWindow *target = dialog_member(parent, hwnd);
    if (!target)
        return 0;
    u32 msg = load(ptr + 8, 4), key = load(ptr + 16, 4);
    if (msg == WmKeyDown || msg == Character || msg == WmSysChar) {
        u32 code = call_target(target, WmCode, key, ptr);
        if (!dialog_member(parent, hwnd)) {
            error(1400);
            return 1;
        }
        if (!(code & WantMessage)) {
            if (msg == WmKeyDown) {
                if (key == 9 && !(code & WantTab)) {
                    dialog_tab(parent, hwnd, queues[running].keys[16] & 128);
                    return 1;
                }
                if (key >= 37 && key <= 40 && !(code & WantArrows)) {
                    dialog_arrow(parent, hwnd, key, ptr);
                    return 1;
                }
                if (key == 13 || key == 27) {
                    default_item(parent, hwnd, key == 27);
                    return 1;
                }
            } else if (msg == WmSysChar || !(code & WantChars)) {
                dialog_shortcut(parent, hwnd, key);
                return 1;
            }
        }
    }
    // Do not dispatch through an HWND replaced by a callback. The
    // application must not translate or dispatch a consumed message twice.
    if (load(ptr, 8) == hwnd && dialog_member(parent, hwnd)) {
        translate_message(ptr);
        dispatch_message(ptr, 0);
    }
    return 1;
}
static u64 dialog_message(u64 parent, u64 ptr, int ansi) {
    if (!ptr)
        return error(87);
    access_at(ptr, 48, R);
    u32 msg = load(ptr + 8, 4);
    if (!ansi || (msg != Character && msg != WmSysChar) || load(ptr + 16, 8) < 128)
        return navigate_message(parent, ptr);
    // IsDialogMessageA takes an ANSI character. Convert in a private
    // guest stack frame so that a window callback can inspect its MSG.
    u32 wide;
    if (!ansi_key(load(ptr + 16, 2), &wide))
        return 0;
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    if (top < STACK_AT(running) + 320 || top > STACK_AT(running) + StackSize)
        fail("dialog message stack", top);
    u64 copy = *sp = (top - 48) & ~15ul;
    memmove(access_at(copy, 48, W), access_at(ptr, 48, R), 48);
    save(copy + 16, 8, wide);
    u64 result = navigate_message(parent, copy);
    *sp = top;
    return result;
}
