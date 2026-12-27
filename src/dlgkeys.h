// Keyboard navigation on the dialog owner's UI thread. A normal application
// window can opt into this processing independently of an RT_DIALOG resource.
enum {
    WantArrows = 1,
    WantTab = 2,
    WantMessage = 4,
    CanSelect = 8,
    DefaultPush = 16,
    OrdinaryPush = 32,
    RadioCode = 64,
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
    if (!c || !c->shown || !input_enabled(c))
        return;
    u32 code = call_target(c, WmCode, 0, 0);
    c = dialog_member(parent, hwnd);
    if (!c)
        return;
    if (code & CanSelect)
        call_target(c, 0xb1, 0, ~0ul);
    if (dialog_member(parent, hwnd))
        focus_api(ApiSetFocus, hwnd);
}
static void dialog_tab(u64 parent, u64 from, int backwards) {
    GuestWindow *p = local_window(parent);
    if (!p)
        return;
    u64 next = next_dialog(p, from, backwards, 0);
    if (next && next != parent)
        focus_item(parent, next);
}
static void dialog_arrow(u64 parent, u64 from, int reverse) {
    GuestWindow *p = local_window(parent);
    if (!p)
        return;
    u64 next = next_dialog(p, from, reverse, 1);
    GuestWindow *c = dialog_member(parent, next);
    if (!c || next == parent || next == from || !input_enabled(c))
        return;
    u32 code = call_target(c, WmCode, 0, 0);
    c = dialog_member(parent, next);
    if (!c || code & StaticCode)
        return;
    if ((code & RadioCode) && c->klass->kind == ButtonClass && button_kind(c) == BtnAutoRadio)
        call_target(c, BmClick, 0, 0);
    else
        focus_api(ApiSetFocus, next);
}
static void default_item(u64 parent, u64 from, u32 code, int cancel) {
    GuestWindow *p = local_window(parent);
    if (!p)
        return;
    u32 id = cancel ? 2 : 1;
    if (!cancel) {
        GuestWindow *c = dialog_member(parent, from);
        if (c && c != p && (code & (DefaultPush | OrdinaryPush)))
            id = c->control;
        else {
            u32 def = call_target(p, GetDefaultID, 0, 0);
            if ((def >> 16) == HasDefaultID)
                id = def & 65535;
        }
    }
    p = dialog_member(parent, parent);
    if (!p)
        return;
    GuestWindow *button = child_control(parent, id);
    if (button && !input_enabled(button))
        return;
    call_target(p, WmCommand, id & 65535, button ? button->hwnd : 0);
}
static u32 fold_dialog_key(u32 ch) {
    return ch >= 'a' && ch <= 'z' ? ch - 32 : ch;
}
static int dialog_shortcut(u64 parent, u64 from, u32 key) {
    if (key < 32 || key > 65535)
        return 0;
    DialogOrder d = dialog_order(parent, from, 0);
    for (unsigned i = 0; i < d.count; i++) {
        u64 hwnd = d.list[(i + d.pos) % d.count];
        GuestWindow *c = dialog_member(parent, hwnd);
        if (!c || !c->shown || !input_enabled(c) ||
            (c->klass->kind != StaticClass && c->klass->kind != ButtonClass))
            continue;
        for (unsigned n = 0; n + 1 < 64 && c->title[n]; n++) {
            if (c->title[n] != '&')
                continue;
            u16 letter = c->title[++n];
            if (letter == '&' || fold_dialog_key(letter) != fold_dialog_key(key))
                continue;
            u32 code = call_target(c, WmCode, 0, 0);
            c = dialog_member(parent, hwnd);
            if (!c)
                return 1;
            if (code & StaticCode)
                dialog_tab(parent, hwnd, 0);
            else if (code & ButtonCode)
                call_target(c, BmClick, 0, 0);
            return 1;
        }
    }
    return 0;
}
static u64 navigate_message(u64 parent, u64 ptr) {
    u64 hwnd = load(ptr, 8);
    GuestWindow *target = dialog_member(parent, hwnd);
    if (!target)
        return 0;
    u32 msg = load(ptr + 8, 4), key = load(ptr + 16, 4);
    if (msg == WmKeyDown || msg == Character || msg == WmSysChar) {
        u32 code = call_target(target, WmCode, key, ptr);
        if (!dialog_member(parent, hwnd))
            return 1;
        if (!(code & WantMessage)) {
            if (msg == WmKeyDown) {
                if (key == 9 && !(code & WantTab)) {
                    dialog_tab(parent, hwnd, queues[running].keys[16] & 128);
                    return 1;
                }
                if (key >= 37 && key <= 40 && !(code & WantArrows)) {
                    dialog_arrow(parent, hwnd, key < 39);
                    return 1;
                }
                if (key == 13 || key == 27) {
                    default_item(parent, hwnd, code, key == 27);
                    return 1;
                }
            } else if ((msg == WmSysChar || !(code & WantChars)) &&
                       dialog_shortcut(parent, hwnd, key))
                return 1;
        }
    }
    // Do not dispatch through an HWND replaced by a callback. The
    // application must not translate or dispatch a consumed message twice.
    if (load(ptr, 8) == hwnd && dialog_member(parent, hwnd)) {
        translate_message(ptr);
        dispatch_message(ptr);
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
