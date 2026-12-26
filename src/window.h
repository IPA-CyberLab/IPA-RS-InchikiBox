// One popup per process, one UI thread. All callbacks execute guest code.
#define WINDOW_RETURN (GATE + 8192)
enum {
    WmCreate = 1,
    WmDestroy = 2,
    WmQuit = 18,
    WmShow = 24,
    WmNcCreate = 129,
    WmNcDestroy = 130,
    WmKeyDown = 256,
    Atom = 0xc001,
    Window = 0x10001,
    DC = 0x20001,
    Brush = 0x30001
};
typedef struct {
    u64 hwnd;
    u32 message;
    u64 wp, lp;
} Posted;
static Posted queue[QueueLength];
static unsigned qhead, queued, nesting;
static struct {
    u64 proc, instance, hwnd;
    u16 name[64], title[64];
    int shown, dc, brush, destroying;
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
static int post(u64 hwnd, u32 message, u64 wp, u64 lp) {
    if (queued == QueueLength)
        return error(1816);
    queue[(qhead + queued++) % QueueLength] = (Posted){hwnd, message, wp, lp};
    return 1;
}
#include "ime.h"
static int get_message(const u64 *a) {
    if (a[1] || (u32)a[2] || (u32)a[3])
        fail("GetMessageW filters", a[1]);
    while (!queued) {
        Message request = {.op = Key};
        u64 key = rpc(&request);
        if (request.a == 0x307) {
            call_window(0x307, 0, 0);
            Message done = {.op = ClipDelivered};
            rpc(&done);
        } else
            post(window.hwnd, WmKeyDown, ime_virtual_key(key), 1);
    }
    Posted item = queue[qhead++ % QueueLength];
    queued--;
    u8 *out = access_at(a[0], 48, W);
    memset(out, 0, 48);
    encode(out, 8, item.hwnd);
    encode(out + 8, 4, item.message);
    encode(out + 16, 8, item.wp);
    encode(out + 24, 8, item.lp);
    return item.message != WmQuit;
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
    window.hwnd = Window;
    if (!call_window(WmNcCreate, 0, p))
        window.hwnd = 0;
    else if ((u32)call_window(WmCreate, 0, p) == 0xffffffffu) {
        call_window(WmDestroy, 0, 0);
        call_window(WmNcDestroy, 0, 0);
        window.hwnd = 0;
    }
    return window.hwnd;
}
static u64 window_api(unsigned id, const u64 *a) {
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
            fail("quit queue full", queued);
        return 0;
    case ApiTranslateMessage:
        return translate_message(a[0]);
    case ApiGetMessageW:
        return get_message(a);
    case ApiDispatchMessageW:
        if (!window.hwnd || load(a[0], 8) != window.hwnd)
            return error(1400);
        return call_window(load(a[0] + 8, 4), load(a[0] + 16, 8), load(a[0] + 24, 8));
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
        u64 v = rpc(&m);
        if (output)
            return v;
        save(a[3], 8, v);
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
    case ApiGetPixel: {
        if (!window.dc || a[0] != DC)
            return 0xffffffffu;
        Message m = {.op = Pixel, .a = a[1], .b = a[2]};
        return rpc(&m);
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
        return rpc(&m);
    }
    }
    if (!window.hwnd || a[0] != window.hwnd)
        return error(1400);
    switch (id) {
    case ApiDefWindowProcW:
        switch ((u32)a[1]) {
        case WmNcCreate:
            wide_name(window.title, load(a[3] + 56, 8));
            return 1;
        case WmNcDestroy:
            window.title[0] = 0;
            return 0;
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
        if (old != window.shown)
            call_window(WmShow, window.shown, 0);
        return old;
    }
    case ApiGetWindowTextW: {
        if ((int)a[2] <= 0)
            return 0;
        unsigned i = 0;
        while (window.title[i] && i + 1 < (u32)a[2]) {
            save(a[1] + 2 * i, 2, window.title[i]);
            i++;
        }
        save(a[1] + 2 * i, 2, 0);
        return i;
    }
    case ApiPostMessageW:
        return post(window.hwnd, a[1], a[2], a[3]);
    case ApiGetClientRect:
        save(a[1], 8, 0);
        save(a[1] + 8, 4, Width);
        save(a[1] + 12, 4, Height);
        return 1;
    case ApiGetDC:
        if (window.dc)
            fail("DC quota", a[0]);
        window.dc = 1;
        window.foreground = 0;
        window.background = 0xffffff;
        window.mode = 2;
        return DC;
    case ApiReleaseDC: {
        if (!window.dc || a[1] != DC)
            return 0;
        window.dc = 0;
        if (window.shown) {
            Message m = {.op = Present};
            rpc(&m);
        }
        return 1;
    }
    case ApiDestroyWindow:
        if (window.destroying)
            return 0;
        window.destroying = 1;
        call_window(WmDestroy, 0, 0);
        call_window(WmNcDestroy, 0, 0);
        clipboard_window_gone();
        memset(&ime, 0, sizeof ime);
        window.shown = window.dc = window.destroying = 0;
        window.hwnd = 0;
        return 1;
    default:
        fail("unsupported USER32/GDI32 operation", id);
    }
}
