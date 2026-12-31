// One level of synchronous ownership. The broker retains an immutable
// presentation. The GUI thread retains window identity, callbacks and
// control slots. No guest pointers or callbacks are sent to the broker.
static struct {
    int busy, enable, activate, clipboard;
    u64 focus, pending;
    unsigned depth;
    GuestWindow root;
    QueueCaret caret;
    WindowMenu menu;
    MenuLabels bar;
    __typeof__(dialog_state) dialog;
    __typeof__(ime) language;
    unsigned count;
    u8 order[ChildLimit];
} owner_context;

static int can_own(u64 owner) {
    if (owner_context.busy || active_destruction)
        return 0;
    if (!owner)
        return !window.hwnd;
    return SeparatePlanes && owner == window.hwnd && window.owner == running &&
           !window.destroying && !window.moving && !window.incoming && !window.painting &&
           !(dialog_state.hwnd == owner && dialog_state.modal) && !in_callback &&
           thread_memory == (1u << running);
}
static void resume_input(u64 owner, int rollback) {
    if (owner_context.enable && owner == window.hwnd && window.disabled)
        window_api(ApiEnableWindow, (u64[]){owner, 1});
    if (owner_context.activate && owner == window.hwnd && !window.disabled) {
        activate_popup(1);
        // WM_ACTIVATE and WM_SETFOCUS may assign a new target. The old
        // child is only appropriate when undoing a failed suspension.
        if (rollback && owner == window.hwnd && window.active &&
            input_enabled(local_window(owner_context.focus)))
            move_focus(owner_context.focus);
    }
    owner_context.busy = 0;
}
static int begin_owned(u64 owner, int init_dialog) {
    if (!owner)
        return 1;
    if (!can_own(owner))
        return error(50);
    owner_context.busy = 1;
    owner_context.focus = window.focused;
    owner_context.activate = window.active;
    owner_context.enable = !window.disabled;
    int defer = init_dialog && window.active && !ime.raw && !window.klass->kind;
    if (owner_context.enable)
        enable_root(owner, 0, defer);
    if (owner == window.hwnd && window.disabled && !defer)
        activate_popup(0);
    GuestWindow *focus = child_by_id(owner_context.focus);
    if (workspace && focus && focus->update && !focus->dc.id)
        deliver_paints(focus);
    // WM_CANCELMODE, WM_ENABLE and activation dispatch arbitrary guest
    // callbacks. Recheck lifetime and exclusivity after the last one.
    if (window.hwnd != owner || !window.disabled || (!defer && (window.active || window.focused)) ||
        window.moving || window.painting || capture_window || tracking.hwnd || menu_input.hwnd ||
        bar_session.hwnd || thread_memory != (1u << running)) {
        resume_input(owner, 1);
        return error(170);
    }
    // Keep live display DCs bound to their original root and views.
    for (unsigned i = 0; i <= ChildLimit; ++i) {
        if (display_context[i]) {
            resume_input(owner, 1);
            return error(170);
        }
    }
    // A button can enter the modal loop during DispatchMessage.
    // Publish the old focus before suspending that outer drawing batch.
    if (pending_display == owner && window.shown) {
        present_display();
        pending_display = 0;
    }
    u32 mask = 0;
    for (unsigned i = 0; i < child_count; i++)
        mask |= 1u << child_order[i];
    Message park = {.op = SuspendOwner, .value = owner, .a = running, .b = mask};
    if (!rpc(&park)) {
        u32 reason = last_error;
        resume_input(owner, 1);
        return error(reason);
    }
    owner_context.depth = repaint_depth;
    owner_context.pending = pending_display;
    repaint_depth = 0;
    pending_display = 0;
    owner_context.root = window;
    owner_context.caret = queue_caret;
    queue_caret = (QueueCaret){0};
    initial_owner = defer ? &owner_context.root : 0;
    refresh_controls = 0;
    owner_context.dialog = dialog_state;
    owner_context.language = ime;
    owner_context.menu = window_menu;
    owner_context.bar = current_bar;
    owner_context.clipboard = clip_window;
    owner_context.count = child_count;
    memcpy(owner_context.order, child_order, child_count);
    reserved_children = mask;
    child_count = 0;
    modal_owner = owner;
    memset(&window, 0, sizeof window);
    memset(&dialog_state, 0, sizeof dialog_state);
    memset(&ime, 0, sizeof ime);
    memset(&window_menu, 0, sizeof window_menu);
    memset(&current_bar, 0, sizeof current_bar);
    clip_window = 0;
    return 1;
}
static void finish_owned(u64 owner) {
    if (!owner)
        return;
    u32 reason = last_error;
    Message restore = {.op = RestoreOwner, .value = owner, .a = running, .b = reserved_children};
    if (owner != modal_owner || window.hwnd || child_count || !rpc(&restore))
        fail("dialog owner restore", owner);
    initial_owner = 0;
    modal_owner = reserved_children = 0;
    repaint_depth = owner_context.depth;
    pending_display = owner_context.pending;
    window = owner_context.root;
    queue_caret = owner_context.caret;
    if (queue_caret.hwnd) {
        queues[running].caret_x = queue_caret.x;
        queues[running].caret_y = queue_caret.y;
    }
    dialog_state = owner_context.dialog;
    ime = owner_context.language;
    window_menu = owner_context.menu;
    current_bar = owner_context.bar;
    clip_window = owner_context.clipboard;
    child_count = owner_context.count;
    memcpy(child_order, owner_context.order, child_count);
    for (unsigned i = 0; i < ChildLimit; ++i)
        if (refresh_controls & (1u << i))
            expose_window(children + i);
    refresh_controls = 0;
    resume_input(owner, 0);
    last_error = reason;
}
