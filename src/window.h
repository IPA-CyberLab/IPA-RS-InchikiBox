// One popup per process, one UI thread. All callbacks execute guest code.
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
    WmNcCreate = 129,
    WmNcDestroy = 130,
    WmKeyDown = 256,
    Atom = 0xc001,
    DC = 0x20001,
    Brush = 0x30001
};
static struct {
    u64 proc, instance, hwnd;
    u16 name[64], title[64];
    unsigned owner;
    int shown, dc, brush, destroying;
    int painting, erase, incoming;
    u64 update;
    u64 clip;
    u32 color, foreground, background, mode;
} window;
static void instruction(void);
static u64 call_guest4(u64 target, u64 first, u64 second, u64 third, u64 fourth) {
    if (++nesting > 8)
        fail("callback recursion", target);
    u64 saved[32], saved_pc = pc, saved_fault = fault_pc;
    memcpy(saved, reg, sizeof reg);
    u64 sp = reg[arm ? 31 : 4];
    u64 base = STACK_AT(running);
    if (sp < base + 256 || sp > base + StackSize)
        fail("guest callback stack", sp);
    sp = (sp - 128) & ~15ul;
    if (arm) {
        reg[0] = first;
        reg[1] = second;
        reg[2] = third;
        reg[3] = fourth;
        reg[30] = WINDOW_RETURN;
        reg[31] = sp;
    } else {
        reg[1] = first;
        reg[2] = second;
        reg[8] = third;
        reg[9] = fourth;
        reg[4] = sp - 40;
        save(reg[4], 8, WINDOW_RETURN);
    }
    pc = target;
    while (pc != WINDOW_RETURN)
        instruction();
    u64 result = reg[0];
    memcpy(reg, saved, sizeof reg);
    pc = saved_pc;
    fault_pc = saved_fault;
    nesting--;
    return result;
}
static u64 call_window(u32 message, u64 wp, u64 lp) {
    return call_guest4(window.proc, window.hwnd, message, wp, lp);
}
static unsigned wide_name(u16 *s, u64 ptr) {
    for (unsigned i = 0; i < 64; i++) {
        s[i] = ptr ? load(ptr + 2 * i, 2) : 0;
        if (!s[i])
            return i;
    }
    fail("window string too long", ptr);
}
#include "message.h"
#include "windowipc.h"
#include "paint.h"
#include "ime.h"
static unsigned client_left(void) {
    return desktop && process_id == guest_pid(1) ? Width : 0;
}
static int release_pointer(void) {
    if (!desktop || !window.hwnd || running != window.owner)
        return error(1400);
    Message request = {.op = PointerState, .a = 2};
    if (!rpc(&request))
        return 0;
    call_window(0x215, 0, 0); // WM_CAPTURECHANGED, no new owner
    return 1;
}
static u64 get_message(const u64 *a, int peek) {
    if (a[1] && a[1] != ~0ul && (!window.hwnd || a[1] != window.hwnd || running != window.owner)) {
        last_error = 1400;
        return peek ? 0 : 0xffffffffu;
    }
    if ((a[2] & 0xffff0000) || (a[3] & 0xffff0000) || (peek && ((u32)a[4] & ~3u)))
        fail("unsupported message filter", a[2]);
    MessageQueue *q = &queues[running];
    for (;;) {
        if (clients == 2 && q->count && window.hwnd && running == window.owner && !window.incoming)
            dispatch_inbox(1);
        for (unsigned i = 0; i < q->count; i++) {
            Posted *item = q->items + i;
            if (matches_message(item->hwnd, item->message, a))
                return remove_message(i, a[0], peek, !peek || (a[4] & 1));
        }
        int owner = window.hwnd && window.owner == running;
        if (owner) {
            // The common single-threaded desktop needs only one broker
            // round trip if no timer can wake it before a key arrives.
            int paint = window.shown && window.update && matches_message(window.hwnd, WmPaint, a);
            int direct =
                !peek && !paint && !nesting && !in_callback && thread_memory == (1u << running);
            for (unsigned i = 0; direct && i < TimerLimit; i++)
                if (timers[i].id && timers[i].owner == running)
                    direct = 0;
            Message request = {.op = Key, .b = peek || paint ? 2 : !direct};
            u64 key = rpc(&request);
            if (request.a == WindowNotice) {
                dispatch_inbox(0);
                continue;
            }
            if (request.a == 0x307) {
                call_window(0x307, 0, 0);
                Message done = {.op = ClipDelivered};
                rpc(&done);
                continue;
            }
            if (key || request.a) {
                unsigned message = request.a ? request.a : WmKeyDown;
                u64 wp = request.a ? key : ime_virtual_key(key);
                u64 lp = request.a && message != Character
                             ? ((request.b & 0xffff0000) | ((request.b - client_left()) & 0xffff))
                             : 1;
                if (message == 0x1f)
                    lp = 0;
                if (!post_at(running, window.hwnd, message, wp, lp, request.c))
                    fail("input queue full", q->count);
                q->items[q->count - 1].point = request.b;
                continue;
            }
            // Synthesize WM_PAINT only when no matching posted message or
            // input is available. Removal does not validate the region.
            if (paint) {
                Posted item = {.hwnd = window.hwnd,
                               .message = WmPaint,
                               .time = uptime_ns() / 1000000,
                               .point = q->last_point};
                write_message(q, item, a[0]);
                return 1;
            }
        }
        u64 deadline = message_timer(a);
        if (!deadline)
            continue;
        if (peek)
            return 0;
        if (nesting || in_callback)
            fail("blocking GetMessageW inside callback", running);
        if (deadline == ~0ul && !(owner && (desktop || clients == 2)) &&
            thread_memory == (1u << running))
            fail("empty message queue without input", running);
        block_until(owner ? WINDOW_WAIT : QUEUE_WAIT, 0, 0xffffffffu);
        threads[running].until = deadline;
        return 0;
    }
}
static u64 dispatch_message(u64 ptr) {
    access_at(ptr, 48, R);
    u64 handle = load(ptr, 8), wp = load(ptr + 16, 8), lp = load(ptr + 24, 8);
    u32 msg = load(ptr + 8, 4);
    if (msg == TimerMessage && lp) {
        access_at(lp, arm ? 4 : 1, X);
        call_guest4(lp, handle, msg, wp, (u32)(uptime_ns() / 1000000));
        return 0;
    }
    if (!handle)
        return 0;
    if (window.hwnd != handle || window.owner != running)
        return error(1400);
    return call_window(msg, wp, lp);
}
static u64 create_window(const u64 *a) {
    if (!window.proc || window.instance != a[10])
        return error(1407);
    if (window.hwnd || a[8] || a[9] || (u32)a[0] || (u32)a[3] != 0x80000000 || (u32)a[6] != Width ||
        (u32)a[7] != Height || (u32)a[4] || (u32)a[5])
        fail("unsupported popup geometry or style", a[3]);
    if (a[1] != Atom)
        for (unsigned i = 0; i < 64; i++) {
            if (window.name[i] != load(a[1] + i * 2, 2))
                return error(1407);
            if (!window.name[i])
                break;
        }
    // CREATESTRUCTW on a reserved portion of the guest callback stack.
    u64 p = reg[arm ? 31 : 4] - 96;
    access_at(p, 80, W);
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
    save(p + 64, 8, a[1]);
    save(p + 72, 4, a[0]);
    window.owner = running;
    window.hwnd = publish_window(a[2]);
    if (!window.hwnd)
        return 0;
    if (!call_window(WmNcCreate, 0, p))
        forget_window();
    else if ((u32)call_window(WmCreate, 0, p) == 0xffffffffu) {
        call_window(WmDestroy, 0, 0);
        call_window(WmNcDestroy, 0, 0);
        forget_window();
    }
    return window.hwnd;
}
static u64 window_api(unsigned id, const u64 *a) {
    queues[running].active = 1;
    switch (id) {
    case ApiRegisterClassW: {
        if (window.proc)
            return error(1410);
        u64 c = a[0];
        access_at(c, 72, R);
        if (load(c, 4) || load(c + 16, 8) || load(c + 32, 8) || load(c + 40, 8) ||
            load(c + 48, 8) || load(c + 56, 8))
            fail("unsupported WNDCLASSW attributes", c);
        if (!wide_name(window.name, load(c + 64, 8)))
            return error(87);
        window.instance = load(c + 24, 8);
        window.proc = load(c + 8, 8);
        access_at(window.proc, 1, X);
        return Atom;
    }
    case ApiCreateWindowExW:
        return create_window(a);
    case ApiPostQuitMessage:
        if (!post(0, WmQuit, (u32)a[0], 0))
            fail("quit queue full", queues[running].count);
        return 0;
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
    case ApiGetCapture: {
        if (!desktop || !window.hwnd || running != window.owner)
            return 0;
        Message request = {.op = PointerState, .a = 3};
        return rpc(&request) ? window.hwnd : 0;
    }
    case ApiReleaseCapture:
        return release_pointer();
    case ApiPeekMessageW:
    case ApiGetMessageW:
        return get_message(a, id == ApiPeekMessageW);
    case ApiPostThreadMessageW:
        return post_thread(a[0], a[1], a[2], a[3]);
    case ApiFindWindowW:
        return find_window(a[0], a[1]);
    case ApiInSendMessageEx:
        if (a[0])
            return error(87);
        // fall through
    case ApiInSendMessage:
        return window.incoming && running == window.owner;
    case ApiIsWindow:
    case ApiGetWindowThreadProcessId: {
        Message m = {.op = IdentifyWindow, .value = a[0], .a = id == ApiGetWindowThreadProcessId};
        u64 tid = rpc(&m);
        if (id == ApiIsWindow)
            return !!tid;
        if (tid && a[1])
            save(a[1], 4, m.b);
        return tid;
    }
    case ApiGetWindowTextW:
    case ApiGetWindowTextLengthW:
    case ApiGetClassNameW:
        return query_label(id, a);
    case ApiSetWindowTextW:
        if (!window.hwnd || a[0] != window.hwnd || window.owner != running)
            return error(50);
        return call_window(WmSetText, 0, a[1]);
    case ApiSendMessageW:
        if (window.hwnd && a[0] == window.hwnd) {
            if (running != window.owner)
                return error(50);
            return call_window(a[1], a[2], a[3]);
        }
        return send_window(a, 0);
    case ApiPostMessageW:
        if ((u32)a[1] == CopyWindowData)
            return error(1159);
        if (a[0] && a[0] != window.hwnd)
            return send_window(a, 1);
        return post(a[0], a[1], a[2], a[3]);
    case ApiSetTimer:
    case ApiKillTimer:
        return change_timer(id == ApiKillTimer, a);
    case ApiDispatchMessageW:
        return dispatch_message(a[0]);
    case ApiTextOutW:
    case ApiGetTextExtentPoint32W: {
        int output = id == ApiTextOutW;
        if (!window.dc || a[0] != DC)
            return error(InvalidHandle);
        u32 n = a[output ? 4 : 2];
        if (n > TextUnits)
            return error(87);
        Message m = {.op = output ? PaintText : MeasureText,
                     .a = a[1],
                     .b = a[2],
                     .c = window.foreground,
                     .value = window.background | ((u64)window.mode << 32),
                     .n = 2 * n};
        if (m.n)
            memcpy(m.data, access_at(a[output ? 3 : 1], m.n, R), m.n);
        // The immutable IBF1 image was validated before the broker
        // handshake. Compute the same advance without a pipe round trip.
        unsigned advance;
        layout_string(&m, 0, &advance);
        if (output)
            return record_draw(&m);
        save(a[3], 8, advance | (16ul << 32));
        return 1;
    }
    case ApiSetBkMode:
    case ApiGetBkMode: {
        if (!window.dc || a[0] != DC)
            return 0;
        unsigned old = window.mode;
        if (id == ApiSetBkMode) {
            if ((u32)a[1] != 1 && (u32)a[1] != 2)
                return 0;
            window.mode = a[1];
        }
        return old;
    }
    case ApiSetBkColor:
    case ApiSetTextColor:
    case ApiGetTextColor:
    case ApiGetBkColor: {
        if (!window.dc || a[0] != DC)
            return 0xffffffffu;
        u32 *color = (id == ApiSetTextColor || id == ApiGetTextColor) ? &window.foreground
                                                                      : &window.background;
        u32 old = *color;
        if (id == ApiSetTextColor || id == ApiSetBkColor) {
            if ((u32)a[1] > 0xffffff)
                fail("unsupported palette color", a[1]);
            *color = a[1];
        }
        return old;
    }
    case ApiCreateSolidBrush:
        if (window.brush)
            fail("brush quota", a[0]);
        window.brush = 1;
        window.color = (u32)a[0] & 0xffffff;
        return Brush;
    case ApiDeleteObject:
        if (!window.brush || a[0] != Brush)
            return 0;
        window.brush = 0;
        return 1;
    case ApiGetClipBox:
        if (!window.dc || a[0] != DC)
            return error(InvalidHandle);
        write_rect(a[1], window.clip);
        return window.clip >> 48;
    case ApiPtVisible:
    case ApiGetPixel: {
        if (!window.dc || a[0] != DC)
            return id == ApiGetPixel ? 0xffffffffu : 0;
        if (id == ApiPtVisible && window.clip >> 48 != 3) {
            u32 x = a[1], y = a[2];
            return x >= (window.clip & 4095) && x < (window.clip >> 24 & 4095) &&
                   y >= (window.clip >> 12 & 4095) && y < (window.clip >> 36 & 4095);
        }
        Message m = {.op = Pixel, .a = a[1], .b = a[2]};
        flush_draw();
        u32 pixel = rpc(&m);
        return id == ApiGetPixel ? pixel : pixel != 0xffffffffu;
    }
    case ApiFillRect: {
        if (!window.dc || a[0] != DC || !window.brush || a[2] != Brush)
            return 0;
        u64 r = a[1];
        Message m = {.op = Rectangle,
                     .a = load(r, 4),
                     .b = load(r + 4, 4),
                     .c = load(r + 8, 4),
                     .value = window.color | (load(r + 12, 4) << 32)};
        return record_draw(&m);
    }
    }
    if (!window.hwnd || a[0] != window.hwnd)
        return error(1400);
    switch (id) {
    case ApiBeginPaint:
    case ApiEndPaint:
    case ApiValidateRect:
    case ApiInvalidateRect:
    case ApiGetUpdateRect:
    case ApiUpdateWindow:
        return paint_api(id, a);
    case ApiSetCapture: {
        if (!desktop || running != window.owner || !window.shown)
            return error(1400);
        Message request = {.op = PointerState, .a = 1};
        return rpc(&request) ? window.hwnd : 0;
    }
    case ApiScreenToClient:
    case ApiClientToScreen: {
        if (!a[1])
            return error(87);
        u8 *point = access_at(a[1], 8, R | W);
        u32 x = decode(point, 4);
        encode(point, 4, id == ApiClientToScreen ? x + client_left() : x - client_left());
        return 1;
    }
    case ApiDefWindowProcW:
        switch ((u32)a[1]) {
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
            if (window.update) {
                start_paint(0);
                close_dc(0);
            }
            return 0;
        case WmErase:
            return 0; // only classes without a background brush are accepted
        case 0x1f:    // WM_CANCELMODE
            if (desktop)
                release_pointer();
            return 0;
        case 0x200:
        case 0x201:
        case 0x202:
        case 0x204:
        case 0x205:
        case 0x215:
        case WmKeyDown:
        case Character:
        case ImeStart:
        case ImeEnd:
        case WmShow:
        case 0x307:
        case WmCreate:
        case WmDestroy:
            return 0;
        default:
            fail("unsupported default window message", a[1]);
        }
    case ApiShowWindow: {
        if ((u32)a[1] != 0 && (u32)a[1] != 5)
            fail("ShowWindow command", a[1]);
        int old = window.shown;
        window.shown = !!(u32)a[1];
        if (old != window.shown) {
            call_window(WmShow, window.shown, 0);
            if (window.hwnd && window.shown)
                update_area(0, 1, 1);
        }
        return old;
    }
    case ApiGetClientRect:
        save(a[1], 8, 0);
        save(a[1] + 8, 4, Width);
        save(a[1] + 12, 4, Height);
        return 1;
    case ApiGetDC:
        new_dc();
        return DC;
    case ApiReleaseDC: {
        if (!window.dc || window.painting || a[1] != DC)
            return 0;
        close_dc(1);
        return 1;
    }
    case ApiDestroyWindow:
        if (window.destroying)
            return 0;
        if (running != window.owner)
            return error(5);
        window.destroying = 1;
        if (desktop)
            release_pointer();
        call_window(WmDestroy, 0, 0);
        call_window(WmNcDestroy, 0, 0);
        clipboard_window_gone();
        for (unsigned i = 0; i < TimerLimit; i++)
            if (timers[i].hwnd == window.hwnd)
                timers[i].id = 0;
        memset(&ime, 0, sizeof ime);
        if (window.dc)
            close_dc(0);
        if (window.update)
            update_area(0, 0, 0);
        window.shown = window.dc = window.destroying = 0;
        forget_window();
        return 1;
    default:
        fail("unsupported USER32/GDI32 operation", id);
    }
}
