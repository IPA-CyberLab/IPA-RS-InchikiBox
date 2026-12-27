// RT_DIALOG acquisition, object construction and modal lifetime.
// Only a root dialog is supported. A dialog never takes over another
// thread's top-level window or imports resources from a host library.
#include "dlgtemplate.h"
static PopupBox dialog_box(const DialogPart *p) {
    return (PopupBox){dialog_pixel(p->x, 0), dialog_pixel(p->y, 1), dialog_pixel(p->w, 0),
                      dialog_pixel(p->h, 1)};
}
static int dialog_frame(const DialogPart *p, u64 *args) {
    u32 style = p->style & ~(65535u | VisibleStyle);
    u32 ex = p->extended | (p->style & DsModalFrame ? ModalBorder : 0);
    FrameStyle frame = frame_style(style, ex);
    if (!(style & StylePopup) || !accepts_frame(frame))
        return error(50);
    Insets edge = frame_insets(frame);
    PopupBox box = dialog_box(p);
    if (!valid_box(box))
        return error(87);
    box.w += 2 * edge.edge;
    box.h += 2 * edge.edge + edge.caption;
    if (p->style & DsCenter) {
        box.x = ((int)WorkWidth - (int)box.w) / 2;
        box.y = ((int)WorkHeight - (int)box.h) / 2;
    }
    if (!accepts_outer(process_slot(), box, frame))
        return error(87);
    args[0] = ex;
    args[1] = DialogAtom;
    args[3] = style;
    args[4] = box.x;
    args[5] = box.y;
    args[6] = box.w;
    args[7] = box.h;
    return 1;
}
static u64 build_dialog(const DialogTemplate *box, u64 instance, u64 buffer) {
    u64 args[12] = {[2] = buffer, [10] = instance};
    if (!dialog_frame(&box->root, args))
        return 0;
    save_creation_text(buffer, box->root.title);
    memset(&dialog_state, 0, sizeof dialog_state);
    u64 hwnd = create_window(args, 1);
    if (!hwnd)
        return 0;
    dialog_state.hwnd = hwnd;
    window.style |= box->root.style & 0xffffu;
    window.extended |= 0x10000u; // WS_EX_CONTROLPARENT
    for (unsigned i = 0; i < box->count; i++) {
        const DialogPart *p = box->children + i;
        PopupBox r = dialog_box(p);
        save_creation_text(buffer, p->title);
        u64 child[] = {p->extended | SkipParentNotice,
                       p->klass->atom,
                       buffer,
                       p->style | ChildStyle,
                       r.x,
                       r.y,
                       r.w,
                       r.h,
                       hwnd,
                       p->id,
                       instance,
                       0};
        if (!create_child(child, p->klass)) {
            u32 cause = last_error;
            if (hwnd == window.hwnd)
                window_api(ApiDestroyWindow, (u64[]){hwnd});
            return error(cause ? cause : 1407);
        }
        if (p->klass->kind == ButtonClass && (p->style & 15) == BtnDefault)
            dialog_state.default_id = (u16)p->id;
    }
    return hwnd;
}
static u64 first_dialog_tab(u64 hwnd) {
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *c = ordered_child(i);
        if (c->parent == hwnd && c->shown && !c->disabled && (c->style & TabStyle))
            return c->hwnd;
    }
    return 0;
}
static u64 run_modal_dialog(u64 hwnd, u64 msg) {
    u32 cause = 0;
    u64 args[] = {msg, 0, 0, 0, 1};
    while (modal_alive(hwnd)) {
        // PM_REMOVE keeps the import gate intact. Only the synchronous
        // broker wait may block while this C frame owns the modal loop.
        if (!get_message(args, 1, hwnd)) {
            if (modal_alive(hwnd))
                cause = 50;
            break;
        }
        message_seen(args);
        if ((u32)load(msg + 8, 4) == WmQuit) {
            MessageQueue *q = queues + running;
            q->quit_pending = 1;
            q->quit_code = load(msg + 16, 4);
            break;
        }
        if (modal_alive(hwnd) && !navigate_message(hwnd, msg)) {
            translate_message(msg);
            dispatch_message(msg);
        }
    }
    u64 result = dialog_state.result;
    if (own_dialog(hwnd))
        window_api(ApiDestroyWindow, (u64[]){hwnd});
    if (cause) {
        last_error = cause;
        return ~0ul;
    }
    return result;
}
static u64 load_dialog(unsigned id, const u64 *a) {
    int modal = id == ApiDialogBoxParamW || id == ApiDialogBoxIndirectParamW;
    int indirect = id == ApiCreateDialogIndirectParamW || id == ApiDialogBoxIndirectParamW;
    u64 failure = modal ? ~0ul : 0;
    if (window.hwnd || a[2] || active_destruction) {
        last_error = 50;
        return failure;
    }
    if (a[3] && !window_callback(a[3]))
        return failure;
    UiStream reader = {.base = a[1], .length = DialogMaxBytes};
    if (!indirect) {
        UiResource res;
        if (!ui_resource(a[0], a[1], 1, 5, &res))
            return failure;
        reader = (UiStream){.data = res.data, .length = res.size};
    } else if (a[0] && by_module_address(a[0], 1) < 0) {
        last_error = 6;
        return failure;
    }
    DialogTemplate box;
    if (!parse_dialog(reader, &box))
        return failure;
    queues[running].active = 1;
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    if (top < STACK_AT(running) + 1024 || top > STACK_AT(running) + StackSize)
        fail("dialog stack", top);
    u64 scratch = *sp = (top - 128) & ~15ul;
    u64 hwnd = build_dialog(&box, a[0] ? a[0] : exe.va, scratch), result = failure;
    if (hwnd) {
        dialog_state.modal = modal;
        encode(window.extra + 8, 8, a[3]);
        u64 first = first_dialog_tab(hwnd);
        u64 automatic = call_window(WmInitDialog, first, a[4]);
        if (own_dialog(hwnd) && automatic && first && !dialog_state.ending)
            focus_item(hwnd, first);
        if (own_dialog(hwnd) && (modal || (box.root.style & VisibleStyle)) &&
            !dialog_state.ending && !window.shown && !request_show(ShowNormal)) {
            u32 cause = last_error;
            if (own_dialog(hwnd))
                window_api(ApiDestroyWindow, (u64[]){hwnd});
            last_error = cause ? cause : 50;
        } else if (modal)
            result = run_modal_dialog(hwnd, scratch);
        else if (own_dialog(hwnd))
            result = hwnd;
    }
    *sp = top;
    return result;
}
