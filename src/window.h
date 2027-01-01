// One active top-level window and an optional disabled owner per UI process. The predefined
// controls are dispatched here, every application callback executes guest code.
enum {
    WmCreate = 1,
    WmDestroy = 2,
    WmSetText = 12,
    WmGetText = 13,
    WmTextLength = 14,
    WmPaint = 15,
    WmClose = 16,
    WmQuit = 18,
    WmErase = 20,
    WmShow = 24,
    WmSetFont = 0x30,
    WmGetFont = 0x31,
    WmSystemCommand = 0x112,
    WmEnterSizeMove = 0x231,
    WmExitSizeMove = 0x232,
    WmMoving = 0x216,
    WmSizing = 0x214,
    SystemSize = 0xf000,
    SystemMove = 0xf010,
    SystemMinimize = 0xf020,
    SystemMaximize = 0xf030,
    SystemClose = 0xf060,
    SystemKeyMenu = 0xf100,
    SystemRestore = 0xf120,
    WmNcCreate = 129,
    WmNcDestroy = 130,
    WmKeyDown = 256,
    WmKeyUp = 257,
    WmSysKeyDown = 0x104,
    WmSysKeyUp = 0x105,
    WmWheel = 0x20a
};
#include "surface.h"
#include "classes.h"
#include "wintree.h"
#include "editbuffer.h"
#include "textwork.h"
static void instruction(void);
static void thread_boundary(void);
// Optional arguments 6..9 are integers, guest addresses or handles. The
// reserved scratch area also holds ARM64's ninth argument and x64 home space.
static u64 call_guest_args(u64 target, u64 first, u64 second, u64 third, u64 fourth, u64 fifth,
                           const u64 *tail) {
    if (++nesting > 8)
        fail("callback recursion", target);
    u64 saved[32], saved_pc = pc, saved_fault = fault_pc;
    memcpy(saved, reg, sizeof reg);
    u64 sp = reg[arm ? 31 : 4];
    if (!guest_stack_room(sp, 256))
        fail("guest callback stack", sp);
    sp = (sp - 128) & ~15ul;
    if (arm) {
        reg[0] = first;
        reg[1] = second;
        reg[2] = third;
        reg[3] = fourth;
        reg[4] = fifth;
        if (tail) {
            for (unsigned i = 0; i < 3; i++)
                reg[5 + i] = tail[i];
            save(sp, 8, tail[3]);
        }
        reg[30] = WINDOW_RETURN;
        reg[31] = sp;
    } else {
        reg[1] = first;
        reg[2] = second;
        reg[8] = third;
        reg[9] = fourth;
        reg[4] = sp - 40;
        save(reg[4], 8, WINDOW_RETURN);
        save(reg[4] + 40, 8, fifth);
        if (tail)
            for (unsigned i = 0; i < 4; i++)
                save(reg[4] + 48 + 8 * i, 8, tail[i]);
    }
    pc = target;
    unsigned origin = running;
    int cooperative = in_action_body(), outer_window = in_window_body();
    if (cooperative && window_caller)
        fail("overlapping installer and window callback schedules", running);
    while (pc != WINDOW_RETURN || running != origin) {
        instruction();
        // Keep ordinary window dispatch synchronous. One explicit wait
        // can park the outer handler. Other guest threads run through
        // their usual instruction boundaries until the owner is resumed.
        if (cooperative ||
            (outer_window && (running != origin || threads[origin].state == Blocked))) {
            if (pc == WINDOW_RETURN && running != origin)
                fail("guest callback returned on a different thread", running);
            // The guest's stack and registers, including a pending wait
            // result, are saved by the regular scheduler. Only the caller
            // has the outer host callback frame. Loader callbacks remain
            // serialized and nested guest calls cannot switch threads.
            thread_boundary();
            nesting = running == origin;
        }
    }
    u64 result = reg[0];
    memcpy(reg, saved, sizeof reg);
    pc = saved_pc;
    fault_pc = saved_fault;
    nesting--;
    return result;
}
static u64 call_guest5(u64 target, u64 first, u64 second, u64 third, u64 fourth, u64 fifth) {
    return call_guest_args(target, first, second, third, fourth, fifth, 0);
}
// An application callback may make an import call, which reads the
// interrupted thread's LastErrorValue directly from its TEB.
static void ui_thread_error(u32 code) {
    last_error = code;
    save(TEB + 0x68, 4, code);
}
static u64 call_guest4(u64 target, u64 first, u64 second, u64 third, u64 fourth) {
    return call_guest5(target, first, second, third, fourth, 0);
}
static u64 control_proc(GuestWindow *w, u32 message, u64 wp, u64 lp);
static u64 dialog_proc(u64 hwnd, u32 msg, u64 wp, u64 lp);
// A saved procedure must not temporarily replace the active one: a
// nested SendMessage is dispatched to the current subclass.
static u64 invoke_procedure(GuestWindow *w, u64 proc, u32 message, u64 wp, u64 lp) {
    if (!w || !w->hwnd || w->owner != running)
        return error(1400);
    if (w->klass->kind == DialogClass && proc == w->klass->proc)
        return dialog_proc(w->hwnd, message, wp, lp);
    if (w->klass->kind && proc == w->klass->proc)
        return control_proc(w, message, wp, lp);
    int outer = !nesting && !in_callback && !action_caller && !window_caller;
    if (outer)
        window_caller = running + 1;
    u64 result = call_guest4(proc, w->hwnd, message, wp, lp);
    if (outer)
        window_caller = 0;
    return result;
}
static u64 raw_target(GuestWindow *w, u32 message, u64 wp, u64 lp) {
    return invoke_procedure(w, w ? w->proc : 0, message, wp, lp);
}
static u64 to_ansi_proc(GuestWindow *w, u64 proc, u32 message, u64 wp, u64 lp);
static u64 call_target(GuestWindow *w, u32 message, u64 wp, u64 lp) {
    if (w && w->ansi && w->hwnd && w->owner == running)
        return to_ansi_proc(w, w->proc, message, wp, lp);
    return raw_target(w, message, wp, lp);
}
static u64 call_window(u32 message, u64 wp, u64 lp) {
    return call_target(&window, message, wp, lp);
}
static unsigned wide_name(u16 *s, u64 ptr) {
    for (unsigned i = 0; i < 64; i++) {
        s[i] = ptr ? load(ptr + 2 * i, 2) : 0;
        if (!s[i])
            return i;
    }
    fail("window string too long", ptr);
}
#include "ansiqueue.h"
#include "message.h"
#include "windowipc.h"
static void refresh_child_caret(GuestWindow *w);
#include "paint.h"
#include "ime.h"
#include "focus.h"
#include "metrics.h"
#include "caret.h"
#include "placement.h"
// The broker arbitrates capture across processes. The worker can only
// choose a target in its own thread and reports the precise HWND locally.
static u64 take_pointer(GuestWindow *target) {
    if (target->owner != running || target->destroying)
        return error(1400);
    u64 previous = capture_window;
    if (desktop && !previous) {
        Message request = {.op = PointerState, .a = 1};
        rpc(&request);
        Message verify = {.op = PointerState, .a = 3};
        if (!rpc(&verify))
            return 0;
    }
    capture_window = target->hwnd;
    GuestWindow *old = local_window(previous);
    if (old)
        call_target(old, 0x215, 0, capture_window);
    return previous;
}
static int clear_pointer(int notify) {
    if (!window.hwnd || running != window.owner)
        return error(1400);
    if (!capture_window)
        return 1;
    if (desktop) {
        Message request = {.op = PointerState, .a = 2};
        if (!rpc(&request))
            return 0;
    }
    GuestWindow *old = local_window(capture_window);
    capture_window = 0;
    if (old && notify)
        call_target(old, 0x215, 0, 0);
    return 1;
}
static int release_pointer(void) {
    return clear_pointer(1);
}
#include "menuapi.h"
#include "frameinput.h"
#include "menuevent.h"
#include "barevent.h"
// Normal and modal loops must renew the same allowance and service
// foreground, cross-process and clipboard requests in the same order.
static int consume_notice(Message *request, u64 *key) {
    *key = rpc(request);
    if (request->inherit &&
        !renew(&instructions, request->inherit, StepBurst, StepCredit, TotalSteps))
        fail("invalid input serial or instruction allowance", request->inherit);
    if (request->a == GainedForeground || request->a == ViewerCommand) {
        receive_selection(*key, request->a == ViewerCommand ? request->b : 0);
        return 1;
    }
    if (request->a == LostForeground) {
        activate_popup(0);
        return 1;
    }
    if (request->a == WindowNotice) {
        dispatch_inbox(0);
        return 1;
    }
    if (request->a == 0x307) {
        call_window(0x307, 0, 0);
        Message done = {.op = ClipDelivered};
        rpc(&done);
        return 1;
    }
    return 0;
}
#include "modalwait.h"
#include "trackpopup.h"
#include "msgwait.h"
static int modal_alive(u64 hwnd);
static u64 get_message(const u64 *a, int peek, u64 modal, int ansi) {
    if (a[1] && a[1] != ~0ul && (!local_window(a[1]) || running != window.owner)) {
        last_error = 1400;
        return peek ? 0 : 0xffffffffu;
    }
    if ((a[2] & 0xffff0000) || (a[3] & 0xffff0000) || (peek && ((u32)a[4] & ~3u)))
        fail("unsupported message filter", a[2]);
    MessageQueue *q = &queues[running];
    for (;;) {
        if (clients > 1 && q->count && window.hwnd && running == window.owner && !window.incoming)
            dispatch_inbox(1);
        // An incoming callback can end the dialog or close the window.
        // Leave subsequent posted messages to the caller's own loop.
        if (modal && !modal_alive(modal))
            return 0;
        q->quit_hint = 0;
        unsigned held = 0;
        for (unsigned i = 0; i < q->count; i++) {
            Posted *item = q->items + i;
            held += held_message(item->hwnd);
            if (matches_message(item->hwnd, item->message, a))
                return remove_message(i, a[0], peek, !peek || (a[4] & 1), ansi);
        }
        // PostQuitMessage marks the queue. Regular posted messages
        // precede this synthesized WM_QUIT, even across a range filter.
        if (q->quit_pending && q->count == held) {
            Posted quit = {.message = WmQuit,
                           .wp = q->quit_code,
                           .time = uptime_ns() / 1000000,
                           .point = q->last_point};
            // The virtual WM_QUIT has a fresh MSG.time on every peek.
            // It does not replace the last queued message's timestamp.
            // An explicit PostThreadMessage(WM_QUIT) does, via remove_message.
            encode_message(quit, a[0]);
            if (!peek || (a[4] & 1)) {
                q->quit_pending = 0;
                q->quit_hint = 1;
            }
            return peek;
        }
        int owner = window.hwnd && window.owner == running;
        if (owner) {
            // The common single-threaded desktop needs only one broker
            // round trip if no timer can wake it before a key arrives.
            u64 paint = pending_paint();
            if (paint && !matches_message(paint, WmPaint, a))
                paint = 0;
            int direct = (!peek || (modal && workspace)) && !paint &&
                         (!nesting || (modal && modal_owner)) && !in_callback &&
                         thread_memory == (1u << running);
            for (unsigned i = 0; direct && i < TimerLimit; i++)
                if (timers[i].id && timers[i].owner == running && !held_message(timers[i].hwnd))
                    direct = 0;
            Message request = {.op = Key, .b = direct ? 0 : peek || paint ? 2 : 1};
            u64 key;
            if (consume_notice(&request, &key))
                continue;
            if (key || request.a) {
                unsigned message = request.a ? request.a : WmKeyDown;
                if (bar_event(message, key, request.b) ||
                    menu_input_event(message, key, request.b) || drag_keys(message, key))
                    continue;
                int outside = 0;
                GuestWindow *recipient = target_input(message, request.b, &outside);
                if (!recipient || !recipient->hwnd)
                    continue;
                int system = window.active && !window.focused &&
                             (message == WmKeyDown || message == WmKeyUp);
                if (!request.a && !system && ime_toggle_key(recipient->hwnd, key))
                    continue;
                u64 wp = request.a || system ? key : ime_virtual_key(recipient->hwnd, key);
                u64 lp = request.a && message != Character ? local_point(recipient, request.b) : 1;
                int stroke = request.a == WmKeyDown || request.a == WmKeyUp;
                if (stroke)
                    lp = key_detail(key, message == WmKeyUp);
                else if (message == WmWheel)
                    lp = request.b; // WM_MOUSEWHEEL takes screen coordinates.
                else if (message == 0x1f)
                    lp = 0;
                if (system)
                    message = message == WmKeyDown ? WmSysKeyDown : WmSysKeyUp;
                if (outside) {
                    wp = outside;
                    lp = request.b;
                    message = 0xa0 + (message - 0x200); // WM_NCMOUSEMOVE and NC button messages
                }
                if (!enqueue_message(running, recipient->hwnd, message, wp, lp, request.c,
                                     input_class(message)))
                    fail("input queue full", q->count);
                q->items[q->count - 1].point = request.b;
                if (stroke)
                    q->items[q->count - 1].input = key;
                continue;
            }
            // Synthesize WM_PAINT only when no matching posted message or
            // input is available. Removal does not validate the region.
            if (paint) {
                Posted item = {.hwnd = paint,
                               .message = WmPaint,
                               .time = uptime_ns() / 1000000,
                               .point = q->last_point};
                write_message(q, item, a[0]);
                return 1;
            }
        }
        u64 deadline = message_timer(a);
        if (!deadline || (modal && modal_alive(modal) && modal_wait(deadline)))
            continue;
        if (peek)
            return 0;
        if (nesting || in_callback)
            fail("blocking GetMessageW inside callback", running);
        if (deadline == ~0ul && !(owner && (desktop || clients > 1)) &&
            thread_memory == (1u << running))
            fail("empty message queue without input", running);
        block_until(owner ? WINDOW_WAIT : QUEUE_WAIT, 0, 0xffffffffu);
        threads[running].until = deadline;
        return 0;
    }
}
static u64 to_wide_proc(GuestWindow *w, u64 proc, u32 msg, u64 wp, u64 lp, unsigned path);
static u64 dispatch_message(u64 ptr, int ansi) {
    access_at(ptr, 48, R);
    u64 handle = load(ptr, 8), wp = load(ptr + 16, 8), lp = load(ptr + 24, 8);
    u32 msg = load(ptr + 8, 4);
    if (msg == TimerMessage && lp) {
        timer_callback(handle, wp, lp);
        return 0;
    }
    if (!handle)
        return 0;
    GuestWindow *w = local_window(handle);
    if (!w || w->owner != running)
        return error(1400);
    repaint_depth++;
    u64 result = !ansi     ? call_target(w, msg, wp, lp)
                 : w->ansi ? raw_target(w, msg, wp, lp)
                           : to_wide_proc(w, w->proc, msg, wp, lp, CharDispatch);
    finish_display();
    return result;
}
// Preserve the caller's stack and the copied strings through nested callbacks.
// Layout from low to high: scratch RECT, CREATESTRUCTW and two 64-WCHAR slots.
typedef struct {
    u64 top, data;
} CreationFrame;
static void save_creation_text(u64 dst, const u16 *text) {
    for (unsigned i = 0; i < 64; i++) {
        save(dst + i * 2, 2, text[i]);
        if (!text[i])
            return;
    }
    fail("unterminated creation text", dst);
}
static CreationFrame creation_frame(const u64 *a, const u16 *title) {
    u64 top = reg[arm ? 31 : 4];
    if (top < STACK_AT(running) + 608 || top > stack_top(running))
        fail("guest window creation stack", top);
    u64 p = (top - 336) & ~15ul;
    u16 name[64];
    if (a[1] >= 65536) {
        wide_name(name, a[1]);
        save_creation_text(p + 80, name);
    }
    save_creation_text(p + 208, title);
    reg[arm ? 31 : 4] = p;
    memset(access_at(p, 80, W), 0, 80);
    save(p, 8, a[11]);
    save(p + 8, 8, a[10]);
    save(p + 16, 8, a[9]);
    save(p + 24, 8, a[8]);
    save(p + 32, 4, a[7]);
    save(p + 36, 4, a[6]);
    save(p + 40, 4, a[5]);
    save(p + 44, 4, a[4]);
    save(p + 48, 4, a[3]);
    save(p + 56, 8, a[2]);
    save(p + 64, 8, a[1] < 65536 ? a[1] : p + 80);
    save(p + 72, 4, a[0]);
    return (CreationFrame){top, p};
}
static u64 window_api(unsigned id, const u64 *a);
#include "dialog.h"
#include "childapi.h"
#include "windowinfo.h"
#include "monitor.h"
#include "controls.h"
#include "dlgkeys.h"
#include "dlgproc.h"
#include "windowansi.h"
#include "classansi.h"
static void clear_popup(void) {
    queue_caret = (QueueCaret){0};
    capture_window = 0;
    tracking.hwnd = 0;
    menu_input.hwnd = 0;
    discard_menu();
    release_app_bar();
    clipboard_window_gone();
    cancel_messages(window.hwnd);
    release_ime(&window);
    release_drawing(&window);
    window.shown = window.dc.id = window.destroying = 0;
    forget_window();
}
static u64 load_menu_resource(u64 instance, u64 name, int wide);
static u64 create_window(const u64 *a, int from_dialog) {
    WindowClass *klass = find_class(a[1], a[10] ? a[10] : exe.va);
    if (!klass)
        return error(1407);
    if (from_dialog != (klass->kind == DialogClass))
        return error(50);
    if ((u32)a[3] & ChildStyle)
        return create_child(a, klass);
    if (klass->kind && !from_dialog)
        return error(50);
    FrameStyle style = frame_style(a[3], a[0]);
    if (a[9] && !attachable_bar(a[9]))
        return 0;
    if (window.hwnd || a[8] || !accepts_frame(style))
        fail("unsupported popup geometry or style", a[3]);
    unsigned slot = process_slot();
    PopupBox box = {(int)a[4], (int)a[5], a[6], a[7]};
    if (desktop && !workspace && !box.x && !box.y)
        box.x = default_box(slot).x;
    if (!accepts_outer(slot, box, style))
        return error(87);
    u64 creation[12];
    int from_class = !a[9] && klass->menu;
    if (from_class) {
        memcpy(creation, a, sizeof creation);
        creation[9] = load_menu_resource(klass->instance, klass->menu, 1);
        if (!creation[9]) {
            // An absent class resource leaves the window without a menu.
            // Never hide invalid templates or resource exhaustion.
            if (last_error < 1812 || last_error > 1815)
                return 0;
            from_class = 0;
        }
        a = creation;
    }
    if (klass->menu) {
        // The first callback may read the thread error from the TEB.
        ui_thread_error(0);
    }
    initialize_window(&window, klass, a, box);
    window.hwnd = publish_window(a[2]);
    if (!window.hwnd) {
        if (from_class)
            free_menu_tree(app_menu(a[9]));
        return 0;
    }
    // A default input context is available to the first WM_NCCREATE.
    // The application may still disable it before WM_CREATE.
    ime_for_window(&window);
    klass->windows++;
    u64 handle = window.hwnd;
    if (a[9] && !publish_bar(a[9])) {
        if (!from_class)
            window.control = 0;
        clear_popup();
        return 0;
    }
    CreationFrame frame = creation_frame(a, window.title);
    u64 p = frame.data;
    window.initial_layout = !(style.style & StylePopup);
    if (window.initial_layout || (style.style & SizingBorder)) {
        if (!constrain_size(handle, &box)) {
            reg[arm ? 31 : 4] = frame.top;
            return 0;
        }
        if (box.w != window.outer.w || box.h != window.outer.h) {
            if (!accepts_outer(slot, box, style) || !commit_box(box, 0, 0)) {
                clear_popup();
                reg[arm ? 31 : 4] = frame.top;
                return error(87);
            }
        }
    }
    if (!call_window(WmNcCreate, 0, p)) {
        if (window.hwnd == handle) {
            window.destroying = 1;
            active_destruction = 1;
            finish_descendants(&window);
            call_window(WmNcDestroy, 0, 0);
            active_destruction = 0;
            clear_popup();
        }
    } else if (window.hwnd == handle) {
        u64 rect = p - 16;
        write_box(rect, box);
        if (call_window(WmNcCalc, 0, rect) || !is_client_box(rect, window.box))
            fail("unsupported initial nonclient area", handle);
    }
    if (window.hwnd == handle) {
        save(p + 56, 8, a[2] ? p + 208 : 0);
        ime_started |= 1u << running;
        if ((u32)call_window(WmCreate, 0, p) == 0xffffffffu && window.hwnd == handle)
            window_api(ApiDestroyWindow, (u64[]){handle});
    }
    reg[arm ? 31 : 4] = frame.top;
    if (window.hwnd == handle && !window.initial_layout)
        call_window(WmSize, 0, pair16(window.box.w, window.box.h));
    if (window.hwnd == handle && !window.initial_layout)
        call_window(WmMove, 0, pair16(window.box.x, window.box.y));
    if (window.hwnd == handle && (a[3] & VisibleStyle))
        request_show(ShowCurrent);
    return window.hwnd == handle ? handle : 0;
}
static u64 enable_root(u64 hwnd, u32 enabled, int defer_focus) {
    int previous = window.disabled, disabled = !enabled;
    if (window.owner != running)
        return error(5);
    if (disabled)
        call_window(0x1f, 0, 0);
    if (hwnd != window.hwnd)
        return error(1400);
    if (previous != disabled) {
        window.disabled = disabled;
        if (!submit_box(window.outer, window.shown, 0)) {
            window.disabled = previous;
            return 0;
        }
        if (disabled && !defer_focus)
            focus_change(0);
        if (window.hwnd == hwnd)
            call_window(10, !disabled, 0);
    }
    return previous;
}
static u64 desktop_dc(unsigned id, u64 hwnd, u64 handle);
static u64 window_api(unsigned id, const u64 *a) {
    queues[running].active = 1;
    if ((id == ApiGetDC || id == ApiReleaseDC) && (!a[0] || a[0] == DesktopHandle))
        return desktop_dc(id, a[0], id == ApiReleaseDC ? a[1] : 0);
    switch (id) {
    case ApiSetForegroundWindow:
        return bring_forward(a[0], 0);
    case ApiGetForegroundWindow: {
        Message m = {.op = ReadGuiThread};
        return rpc(&m);
    }
    case ApiCreateCaret:
    case ApiDestroyCaret:
    case ApiShowCaret:
    case ApiHideCaret:
    case ApiSetCaretPos:
    case ApiGetCaretPos:
    case ApiGetCaretBlinkTime:
        return caret_api(id, a);
    case ApiGetGUIThreadInfo:
        return gui_thread(a[0], a[1]);
    case ApiGetActiveWindow:
    case ApiGetFocus:
    case ApiSetActiveWindow:
    case ApiSetFocus:
        return focus_api(id, a[0]);
    case ApiRegisterClassA:
    case ApiRegisterClassExA:
    case ApiUnregisterClassA:
    case ApiGetClassInfoA:
    case ApiGetClassInfoExA:
    case ApiCreateWindowExA:
    case ApiFindWindowA:
    case ApiFindWindowExA:
        return class_ansi(id, a);
    case ApiDefWindowProcA:
        return default_ansi(a);
    case ApiGetWindowLongPtrA:
        return property_ansi(ApiGetWindowLongPtrW, a);
    case ApiGetWindowLongA:
        return property_ansi(ApiGetWindowLongW, a);
    case ApiGetClassLongPtrA:
        return property_ansi(ApiGetClassLongPtrW, a);
    case ApiGetClassLongA:
        return property_ansi(ApiGetClassLongW, a);
    case ApiSetWindowLongPtrA:
        return property_ansi(ApiSetWindowLongPtrW, a);
    case ApiSetWindowLongA:
        return property_ansi(ApiSetWindowLongW, a);
    case ApiSetClassLongPtrA:
        return property_ansi(ApiSetClassLongPtrW, a);
    case ApiSetClassLongA:
        return property_ansi(ApiSetClassLongW, a);
    case ApiRegisterClassW:
    case ApiRegisterClassExW:
        return register_class(a[0], id == ApiRegisterClassExW, 0);
    case ApiGetClassInfoW:
    case ApiGetClassInfoExW:
        return class_info(a, id == ApiGetClassInfoExW, 0);
    case ApiUnregisterClassW:
        return unregister_class(a[0], a[1]);
    case ApiCallWindowProcA:
    case ApiCallWindowProcW:
        return call_previous(a, id == ApiCallWindowProcA);
    case ApiCreateWindowExW:
        return create_window(a, 0);
    case ApiGetDialogBaseUnits:
        return pair16(DialogBaseX, DialogBaseY);
    case ApiMapDialogRect:
        return map_dialog_rect(a[0], a[1]);
    case ApiDefDlgProcW:
        return dialog_proc(a[0], a[1], a[2], a[3]);
    case ApiEndDialog:
        return end_dialog(a[0], a[1]);
    case ApiMonitorFromPoint:
    case ApiMonitorFromRect:
    case ApiMonitorFromWindow:
    case ApiGetMonitorInfoA:
    case ApiGetMonitorInfoW:
    case ApiEnumDisplayDevicesA:
    case ApiEnumDisplayDevicesW:
    case ApiEnumDisplaySettingsA:
    case ApiEnumDisplaySettingsW:
    case ApiEnumDisplaySettingsExA:
    case ApiEnumDisplaySettingsExW:
    case ApiEnumDisplayMonitors:
    case ApiSystemParametersInfoW:
        return monitor_api(id, a);
    case ApiGetDpiForSystem:
        // The single virtual monitor uses 96 DPI for every process context.
        return LogicalDpi;
    case ApiGetDpiForWindow: {
        PopupBox box;
        unsigned flags;
        if (!inspect_popup(a[0], &box, &flags))
            return error(87);
        return LogicalDpi;
    }
    case ApiEndMenu:
        return finish_popup_tracking();
    case ApiTrackPopupMenu:
    case ApiTrackPopupMenuEx:
        return track_popup(id, a);
    case ApiGetMenuItemRect:
    case ApiGetMenuBarInfo:
    case ApiMenuItemFromPoint:
        return menu_geometry(id, a);
    case ApiCreateMenu:
    case ApiCreatePopupMenu:
    case ApiDestroyMenu:
    case ApiAppendMenuW:
    case ApiInsertMenuW:
    case ApiModifyMenuW:
    case ApiCheckMenuItem:
    case ApiCheckMenuRadioItem:
    case ApiGetMenuStringW:
    case ApiInsertMenuItemW:
    case ApiSetMenuItemInfoW:
    case ApiGetMenuContextHelpId:
    case ApiSetMenuContextHelpId:
    case ApiGetMenuInfo:
    case ApiSetMenuInfo:
    case ApiSetMenu:
    case ApiGetSystemMenu:
    case ApiGetMenu:
    case ApiIsMenu:
    case ApiGetMenuItemCount:
    case ApiGetMenuItemID:
    case ApiGetMenuState:
    case ApiGetSubMenu:
    case ApiGetMenuDefaultItem:
    case ApiSetMenuDefaultItem:
    case ApiEnableMenuItem:
    case ApiDeleteMenu:
    case ApiRemoveMenu:
    case ApiDrawMenuBar:
    case ApiGetMenuItemInfoW:
        return menu_api(id, a);
    case ApiGetSystemMetrics:
        return system_metric((int)a[0], LogicalDpi);
    case ApiGetSystemMetricsForDpi:
        return system_metric((int)a[0], (u32)a[1]);
    case ApiAdjustWindowRect:
    case ApiAdjustWindowRectEx:
    case ApiAdjustWindowRectExForDpi:
        return adjust_window_rect(id, a);
    case ApiGetWindowInfo:
    case ApiGetWindowPlacement:
    case ApiSetWindowPlacement:
    case ApiIsIconic:
    case ApiIsZoomed:
        return window_information(id, a);
    case ApiGetDesktopWindow:
        return DesktopHandle;
    case ApiIsChild:
        return child_of(a[0], a[1]);
    case ApiEnumWindows:
        return enum_windows(a[0], a[1]);
    case ApiEnumChildWindows:
        return enum_children(a);
    case ApiFindWindowExW:
        return find_child_window(a);
    case ApiGetNextDlgTabItem:
    case ApiGetNextDlgGroupItem:
    case ApiGetDlgItemInt:
    case ApiSetDlgItemInt:
    case ApiCheckRadioButton:
    case ApiIsDlgButtonChecked:
    case ApiCheckDlgButton:
        return dialog_api(id, a);
    case ApiGetDlgItem:
    case ApiGetDlgCtrlID:
    case ApiGetDlgItemTextW:
    case ApiSetDlgItemTextW:
    case ApiSendDlgItemMessageW:
        return item_api(id, a);
    case ApiChildWindowFromPoint:
    case ApiChildWindowFromPointEx: {
        GuestWindow *w = local_window(a[0]);
        if (!w)
            return error(1400);
        return child_point(w, a[1], id == ApiChildWindowFromPoint ? 0 : a[2]);
    }
    case ApiGetLastActivePopup:
    case ApiGetWindow:
    case ApiGetTopWindow: {
        GuestWindow *w = local_window(a[0]);
        unsigned which = id == ApiGetTopWindow ? 5 : id == ApiGetLastActivePopup ? 7 : (u32)a[1];
        if (id == ApiGetWindow && which > 6)
            return error(87);
        if (which == 7 && w && w->parent)
            return a[0];
        if (w && (w->parent || which == 5))
            return child_relation(w, which);
        Message req = {.op = RelatedPopup,
                       .value = id == ApiGetTopWindow && !a[0] ? DesktopHandle : a[0],
                       .a = which};
        return rpc(&req);
    }
    case ApiWindowFromPoint: {
        Message req = {.op = HitPopup, .a = a[0], .b = a[0] >> 32};
        u64 handle = rpc(&req);
        if (handle && handle == window.hwnd && child_count)
            return deepest_client((int)a[0], (int)(a[0] >> 32))->hwnd;
        return handle;
    }
    case ApiGetWindowRect:
    case ApiGetClientRect:
    case ApiGetAncestor:
    case ApiGetParent:
    case ApiIsWindowVisible:
    case ApiIsWindowEnabled:
        return popup_query(id, a);
    case ApiMapWindowPoints:
        return map_points(a[0], a[1], a[2], a[3], 0);
    case ApiPostQuitMessage:
        queues[running].quit_pending = 1;
        queues[running].quit_code = a[0];
        queues[running].changed |= QsPosted;
        return 0;
    case ApiGetKeyState:
    case ApiGetKeyboardState:
    case ApiSetKeyboardState:
    case ApiMapVirtualKeyA:
    case ApiGetKeyboardLayout:
    case ApiGetKeyboardLayoutList:
    case ApiGetKeyboardLayoutNameA:
    case ApiGetKeyboardLayoutNameW:
    case ApiGetKeyboardType:
    case ApiGetKeyNameTextA:
    case ApiGetKeyNameTextW:
    case ApiMapVirtualKeyExA:
    case ApiMapVirtualKeyExW:
    case ApiVkKeyScanA:
    case ApiVkKeyScanW:
    case ApiVkKeyScanExA:
    case ApiVkKeyScanExW:
    case ApiToAscii:
    case ApiToAsciiEx:
    case ApiToUnicode:
    case ApiToUnicodeEx:
    case ApiMapVirtualKeyW:
        return key_api(id, a);
    case ApiIsDialogMessageW:
    case ApiIsDialogMessageA:
        return dialog_message(a[0], a[1], id == ApiIsDialogMessageA);
    case ApiTranslateMessage:
        return translate_message(a[0]);
    case ApiGetMessageTime:
        return queues[running].last_time;
    case ApiGetMessagePos:
        return queues[running].last_point;
    case ApiGetCursorPos: {
        if (!a[0])
            return error(87);
        Message request = {.op = PointerState};
        if (!rpc(&request))
            return 0;
        save(a[0], 4, request.b & 0xffff);
        save(a[0] + 4, 4, request.b >> 16);
        return 1;
    }
    case ApiGetCapture:
        return window.hwnd && running == window.owner ? capture_window : 0;
    case ApiReleaseCapture:
        return release_pointer();
    case ApiGetInputState:
    case ApiGetQueueStatus:
    case ApiWaitMessage:
    case ApiMsgWaitForMultipleObjects:
    case ApiMsgWaitForMultipleObjectsEx:
        return message_status(id, a);
    case ApiPeekMessageA:
    case ApiGetMessageA:
    case ApiPeekMessageW:
    case ApiGetMessageW: {
        int peek = id == ApiPeekMessageA || id == ApiPeekMessageW;
        int ansi = id == ApiPeekMessageA || id == ApiGetMessageA;
        u64 result = get_message(a, peek, 0, ansi);
        if (threads[running].state != Blocked && result != WaitFailed)
            message_seen(a);
        return result;
    }
    case ApiPostThreadMessageA:
    case ApiPostMessageA: {
        int thread = id == ApiPostThreadMessageA;
        if ((u32)a[1] == CopyWindowData)
            return error(1159);
        u64 next[4] = {a[0], a[1], a[2], a[3]};
        int status = ansi_character(thread ? CharThreadPost : CharPost, a[0], 0, a[1], next + 2);
        if (status != CharComplete)
            return status == CharPending;
        return window_api(thread ? ApiPostThreadMessageW : ApiPostMessageW, next);
    }
    case ApiPostThreadMessageW:
        return post_thread(a[0], a[1], a[2], a[3]);
    case ApiFindWindowW:
        return find_window(0, a[0], a[1]);
    case ApiInSendMessageEx:
        if (a[0])
            return error(87);
        // fall through
    case ApiInSendMessage:
        return window.incoming && running == window.owner;
    case ApiIsWindow:
    case ApiIsWindowUnicode:
    case ApiGetWindowThreadProcessId: {
        GuestWindow *w = local_window(a[0]);
        if (!w)
            w = suspended_child(a[0]);
        if (w) {
            if (id == ApiIsWindowUnicode)
                return !w->ansi;
            if (id != ApiGetWindowThreadProcessId)
                return 1;
            if (a[1])
                save(a[1], 4, process_id);
            return thread_id(w->owner);
        }
        if (id != ApiGetWindowThreadProcessId && a[0] == DesktopHandle)
            return 1;
        Message m = {.op = IdentifyWindow, .value = a[0], .a = id != ApiIsWindow};
        u64 tid = rpc(&m);
        if (id == ApiIsWindowUnicode)
            return tid && !m.c;
        if (id != ApiGetWindowThreadProcessId)
            return !!tid;
        if (tid && a[1])
            save(a[1], 4, m.b);
        return tid;
    }
    case ApiGetWindowTextA:
    case ApiGetWindowTextLengthA:
    case ApiSetWindowTextA:
    case ApiGetClassNameA:
    case ApiRealGetWindowClassA:
    case ApiGetDlgItemTextA:
    case ApiSetDlgItemTextA:
    case ApiSendMessageA:
    case ApiSendDlgItemMessageA:
        return window_ansi(id, a);
    case ApiGetWindowTextW:
        if ((int)a[2] <= 0)
            return 0;
        return query_label(id, a);
    case ApiGetWindowTextLengthW:
    case ApiGetClassNameW:
        return query_label(id, a);
    case ApiRealGetWindowClassW:
        return query_label(ApiGetClassNameW, a);
    case ApiSetWindowTextW: {
        GuestWindow *w = local_window(a[0]);
        if (!w || w->owner != running)
            return error(50);
        return call_target(w, WmSetText, 0, a[1]);
    }
    case ApiSendMessageTimeoutW:
    case ApiSendMessageW: {
        int timed = id == ApiSendMessageTimeoutW;
        if (timed) {
            if ((u32)a[4] & ~0x2bu)
                return error(87);
            if ((u32)a[0] == 0xffff)
                return error(50);
            if (a[6])
                access_at(a[6], 8, W);
        }
        GuestWindow *w = local_window(a[0]);
        if (!w)
            return send_packet(a, 0, timed);
        if (w->owner != running)
            return error(50);
        // The timeout is ignored for a direct call on the same queue.
        u64 result = call_target(w, (u32)a[1], a[2], a[3]);
        if (!timed)
            return result;
        if ((a[4] & 0x20) && !local_window(a[0]))
            return error(1400);
        if (a[6])
            save(a[6], 8, result);
        return 1;
    }
    case ApiPostMessageW:
        if ((u32)a[1] == CopyWindowData)
            return error(1159);
        if (a[0] && !local_window(a[0]))
            return send_window(a, 1);
        return post(a[0], a[1], a[2], a[3]);
    case ApiSetTimer:
    case ApiKillTimer:
        return change_timer(id == ApiKillTimer, a);
    case ApiDispatchMessageA:
    case ApiDispatchMessageW:
        return dispatch_message(a[0], id == ApiDispatchMessageA);
    }
    GuestWindow *w = local_window(a[0]);
    if (!w && id == ApiDefWindowProcW && owner_handoff && a[0] == modal_owner) {
        // Only the inactive transitions can reach the immutable owner.
        if ((u32)a[1] == WmNcActivate && !(u32)a[2])
            return 1;
        if (((u32)a[1] == WmActivate && !(u16)a[2]) || (u32)a[1] == WmKillFocus)
            return 0;
    }
    if (!w)
        return error(1400);
    switch (id) {
    case ApiBeginPaint:
    case ApiEndPaint:
    case ApiValidateRect:
    case ApiInvalidateRect:
    case ApiGetUpdateRect:
    case ApiUpdateWindow:
    case ApiGetDC:
    case ApiReleaseDC:
        return paint_api(w, id, a);
    case ApiGetClassLongW:
    case ApiGetClassLongPtrW:
    case ApiSetClassLongW:
    case ApiSetClassLongPtrW:
        return class_property(w->klass, id, a, 0);
    case ApiGetWindowLongPtrW:
    case ApiSetWindowLongPtrW:
    case ApiGetWindowLongW:
    case ApiSetWindowLongW:
        return window_property(w, id, a, 0);
    }
    if (id == ApiSetCapture)
        return take_pointer(w);
    if (w->parent)
        return child_window_api(w, id, a);
    switch (id) {
    case ApiScreenToClient:
        return map_points(0, a[0], a[1], 1, 1);
    case ApiClientToScreen:
        return map_points(a[0], 0, a[1], 1, 1);
    case ApiEnableWindow:
        return enable_root(a[0], (u32)a[1], 0);
    case ApiMoveWindow:
    case ApiSetWindowPos:
        return move_window(&window, id, a);
    case ApiDefWindowProcW:
        switch ((u32)a[1]) {
        case ImeComposition:
        case ImeCharacter:
            return ime_default(w, a);
        case WmMouseActivate:
            return 1; // MA_ACTIVATE: activate and deliver the button message.
        case WmNcHitTest:
            return frame_hit(guest_frame(&window), window.outer, !!(window.style & MaximizedStyle),
                             (short)a[3], (short)(a[3] >> 16));
        case WmActivate:
            if ((u16)a[2] && !(a[2] >> 16) && !window.disabled)
                focus_change(1);
            return 0;
        case WmNcActivate:
            return 1;
        case WmKillFocus:
        case WmSetFocus:
            return 0;
        case 0xa0:
        case 0xa2:
        case 0xa4:
            return 0;
        case 0xa5:
            if (a[2] == HitSystem || a[2] == HitTitle)
                return call_window(WmContextMenu, window.hwnd, a[3]);
            return 0;
        case WmContextMenu:
            if (a[2] == window.hwnd && (window.style & SystemMenu))
                return call_window(WmSystemCommand, SystemMouseMenu, a[3]);
            return 0;
        case WmMenuCommand:
        case WmInitMenuPopup:
        case WmInitMenu:
        case WmUninitMenuPopup:
        case WmMenuSelect:
        case WmEnterMenuLoop:
        case WmExitMenuLoop:
            return 0;
        case 0xa1:
            if (a[2] == HitMenu)
                return call_window(WmSystemCommand, SystemMouseMenu | HitMenu, a[3]);
            return frame_press(a[2], a[3]);
        case WmSystemCommand:
            switch ((u32)a[2] & 0xfff0) {
            case SystemMouseMenu:
            case SystemKeyMenu:
                if (window.control &&
                    (((a[2] & 0xfff0) == SystemKeyMenu && a[3] != 32) ||
                     ((a[2] & 0xfff0) == SystemMouseMenu && (a[2] & 15) == HitMenu)))
                    return open_bar((a[2] & 0xfff0) == SystemKeyMenu, a[3]);
                return open_menu((a[2] & 0xfff0) == SystemKeyMenu, a[3], (a[2] & 15) == HitSystem);
            case SystemMove:
            case SystemSize:
                return track_command(a[2], a[3]);
            case SystemMinimize:
                request_show(Minimize);
                break;
            case SystemMaximize:
                request_show(ShowMaximized);
                break;
            case SystemRestore:
                request_show(RestorePopup);
                break;
            case SystemClose:
                call_window(WmClose, 0, 0);
                if (window.hwnd != a[0])
                    return error(1400);
                break;
            default:
                return error(50);
            }
            return 0;
        case WmChanged:
            return position_changed(&window, a[3]);
        case WmNcCalc: {
            if (!a[3])
                return error(87);
            u32 x = load(a[3], 4), y = load(a[3] + 4, 4);
            PopupBox proposed = {(int)x, (int)y, load(a[3] + 8, 4) - x, load(a[3] + 12, 4) - y};
            write_box(a[3], drawable_box(&window, proposed));
            return 0;
        }
        case WmEnterSizeMove:
        case WmExitSizeMove:
        case WmMoving:
        case WmSizing:
            return 0;
        case WmChanging:
            return changing_window(a[3]);
        case WmCode:       // No DLGC flags on an ordinary window.
        case GetDefaultID: // A regular DefWindowProc has no default button ID.
        case WmParentNotice:
        case WmMinMaxInfo:
        case WmCommand:
        case 10: // WM_ENABLE
        case WmMove:
        case WmSize:
            return 0;
        case WmClose:
            window_api(ApiDestroyWindow, a);
            return 0;
        case WmSetText:
            return set_caption(a[3]);
        case WmGetText:
            return copy_label(window.title, a[3], a[2]);
        case WmTextLength: {
            unsigned i = 0;
            while (window.title[i])
                i++;
            return i;
        }
        case WmNcCreate:
            wide_name(window.title, load(a[3] + 56, 8));
            return 1;
        case WmNcDestroy:
            window.title[0] = 0;
            return 0;
        case WmPaint:
            return default_paint(&window);
        case WmErase:
            return erase_class(&window, a[2]);
        case 0x1f: // WM_CANCELMODE
            if (bar_session.hwnd)
                return end_bar(0);
            if (menu_input.hwnd)
                return finish_menu(0, 0);
            if (tracking.hwnd)
                return finish_tracking(1, 0);
            if (capture_window)
                release_pointer();
            return 0;
        case 0x200:
        case 0x202:
            if (tracking.hwnd)
                return track_pointer(a[1], a[3]);
            return 0;
        case 0x215:
            if (bar_session.hwnd)
                return end_bar(0);
            if (menu_input.hwnd)
                return finish_menu(0, 0);
            if (tracking.hwnd)
                return finish_tracking(1, 0);
            return 0;
        case 0x201:
        case 0x204:
        case 0x205:
            return 0;
        case 0x2e: // WM_VKEYTOITEM
        case 0x2f: // WM_CHARTOITEM
            return -1;
        case WmSysKeyDown:
            if (a[2] == 121 && window.control)
                return call_window(WmSystemCommand, SystemKeyMenu, 0);
            if (a[2] == 9 || a[2] == 13)
                fail("system command key", a[2]);
            return 0;
        case WmKeyDown:
            if (a[2] == 121 && window.control)
                return call_window(WmSystemCommand, SystemKeyMenu, 0);
            return 0;
        case WmSysChar:
        case WmSysKeyUp:
        case WmKeyUp:
        case WmWheel:
        case Character:
        case ImeStart:
        case ImeEnd:
        case ImeSetContext:
        case ImeNotify: // Notification of an already-applied input context change.
        case WmShow:
        case 0x307:
        case WmCreate:
        case WmDestroy:
            return 0;
        default:
            if ((u32)a[1] >= 0x8000 && (u32)a[1] < 0xc000)
                return 0;
            fail("unsupported default window message", a[1]);
        }
    case ApiOpenIcon:
    case ApiCloseWindow:
        if (w->parent)
            return error(50);
        return toggle_icon(id == ApiOpenIcon);
    case ApiShowWindow: {
        // The initial show option is consumed once. For a popup, an
        // ordinary show does not use it. SW_SHOWDEFAULT does on either
        // style, without changing what GetStartupInfo reports.
        u32 cmd = a[1];
        int normal = (cmd == ShowNormal || cmd == ShowCurrent) && !(window.style & StylePopup);
        if (startup_info.first && (normal || cmd == ShowDefault)) {
            startup_info.first = 0;
            cmd = startup_info.show;
        }
        return show_popup(cmd);
    }
    case ApiDestroyWindow:
        if (window.destroying || active_destruction)
            return error(170);
        if (running != window.owner)
            return error(5);
        window.destroying = 1;
        if (window.front)
            activate_popup(0);
        if (window.hwnd && (window.active || window.focused)) {
            window.active = 0;
            if (window.focused)
                focus_change(0);
            else
                publish_focus();
        }
        if (capture_window)
            release_pointer();
        active_destruction = 1;
        destroy_messages(&window);
        finish_descendants(&window);
        call_window(WmNcDestroy, 0, 0);
        active_destruction = 0;
        clear_popup();
        last_error = 0;
        return 1;
    default:
        fail("unsupported USER32/GDI32 operation", id);
    }
}
