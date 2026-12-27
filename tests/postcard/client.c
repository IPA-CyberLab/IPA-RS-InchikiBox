// A two-way Japanese postcard. The popup, five children and nested text
// field all run as normal Windows window procedures.
#include "../editor/windows.h"
#include "controls.h"
#ifdef CP932_POSTCARD
#include "../post932/bridge.h"
#else
#define FIND_RECIPIENT() FindWindowW(REMOTE, 0)
#define SEND_LETTER SendMessageW
#define POST_CLOSE PostMessageW
#define DEFAULT_ROOT DefWindowProcW
#define READ_NEXT GetMessageW
#define DISPATCH_NEXT DispatchMessageW
#define DRAW_LABEL TextOutW
#define MEASURE_LABEL GetTextExtentPoint32W
#endif
static H compose, edit, incoming, erase, mode, send;
static W draft[Limit + 1], preview[Limit + 1], received[Limit + 1], previous[Limit + 1];
static U composing, entered, last_size, history, sent, open, parent_press, panel_press;
static H pressed;
static int inside;
static void paint(H h);
static void redraw(H h) {
    CHECK(InvalidateRect(h, 0, 0) && UpdateWindow(h), 12);
}
static void redraw_buttons(void) {
    redraw(erase);
    redraw(send);
}
static void changed(void) {
    sent = 0;
    redraw(edit);
    redraw_buttons();
}
static void set_mode(int on) {
    H context = ImmGetContext(edit);
    CHECK(context && ImmSetOpenStatus(context, on), 13);
    open = !!ImmGetOpenStatus(context);
    CHECK(open == (U)on && ImmReleaseContext(edit, context), 14);
}
static void deliver(void) {
    if (!entered || composing)
        return;
    H peer = FIND_RECIPIENT();
    if (!peer) {
        sent = 2;
    } else {
        Envelope letter = {Channel, entered * 2, draft};
        sent = SEND_LETTER(peer, 0x4a, (Word)window, (Word)&letter) == entered ? 1 : 2;
    }
    redraw(send);
}
static Word receive(H sender, const Envelope *e) {
    if (sender != FIND_RECIPIENT() || e->channel != Channel || !e->length ||
        e->length > Limit * 2 || (e->length & 1))
        return 0;
    U size = e->length / 2;
    for (U i = 0; i < size; i++) {
        W c = e->text[i];
        if (c < 32 || (c >= 0xd800 && c <= 0xdfff))
            return 0;
    }
    for (U i = 0; i <= last_size; i++)
        previous[i] = received[i];
    for (U i = 0; i < size; i++)
        received[i] = e->text[i];
    received[size] = 0;
    last_size = size;
    history = 0;
    redraw(incoming);
    return size;
}
static void edit_ime(Word flag) {
    U field = flag & 2048 ? 2048 : 8;
    H context = ImmGetContext(edit);
    CHECK(context, 15);
    W text[128];
    int n = flag ? ImmGetCompositionStringW(context, field, text, sizeof text) : 0;
    CHECK(ImmReleaseContext(edit, context) && n >= 0 && !(n & 1) && n <= (int)sizeof text, 16);
    U count = minimum((U)n / 2, Limit - entered);
    composing = 0;
    for (U i = 0; i < count; i++) {
        if (field == 2048)
            draft[entered++] = text[i];
        else
            preview[composing++] = text[i];
    }
    draft[entered] = preview[composing] = 0;
    changed();
}
static void command(H button, U id) {
    CHECK(GetDlgItem(window, id) == button, 17);
    switch (id) {
    case Clear:
        if (!composing) {
            entered = 0;
            draft[0] = 0;
            changed();
        }
        break;
    case Send:
        deliver();
        break;
    case Mode:
        set_mode(!open);
        redraw(mode);
        break;
    default:
        ExitProcess(18);
    }
    SetFocus(edit);
}
static void request_close(void) {
    closing = 1;
    H peer = FIND_RECIPIENT();
    if (peer)
        CHECK(POST_CLOSE(peer, 16, 0, 0), 19);
    CHECK(DestroyWindow(window), 20);
}
static void verify_point(H h, Word l) {
    Size p = {(short)l, (short)(l >> 16)};
    CHECK(ClientToScreen(h, &p), 21);
    CHECK(GetMessagePos() == ((p.x & 65535u) | ((U)p.y << 16)), 22);
    if (!pressed) {
        CHECK(WindowFromPoint(p) == h, 23);
        CHECK(GetForegroundWindow() == window, 24);
        CHECK(parent_press && (h != edit || panel_press), 25);
        parent_press = panel_press = 0;
    }
}
static int over(H h, Word l) {
    Rect r;
    CHECK(GetClientRect(h, &r), 26);
    return (U)(int)(short)l < (U)r.right && (U)(int)(short)(l >> 16) < (U)r.bottom;
}
static void click(H h, U msg, Word l) {
    if (msg == 0x215) {
        if (pressed == h) {
            pressed = 0;
            redraw(h);
        }
        return;
    }
    if (msg == 0x201) {
        verify_point(h, l);
        if (h == incoming) {
            if (*previous) {
                history = !history;
                redraw(incoming);
            }
            return;
        }
        if (h == edit || h == compose) {
            SetFocus(edit);
            CHECK(GetFocus() == edit, 27);
            return;
        }
        SetCapture(h);
        CHECK(GetCapture() == h, 28);
        pressed = h;
        inside = 1;
        redraw(h);
        return;
    }
    if (pressed != h)
        return;
    verify_point(h, l);
    inside = over(h, l);
    if (msg == 0x202) {
        CHECK(ReleaseCapture() && !pressed, 29);
        if (inside)
            SendMessageW(window, 0x111, GetDlgCtrlID(h), (Word)h);
    } else
        redraw(h);
}
static Word child_proc(H h, U msg, Word w, Word l) {
    switch (msg) {
    case 0x210:
        if ((W)w == 0x201)
            panel_press = 1;
        return 0;
    case 20:
        return 1;
    case 15:
        paint(h);
        return 0;
    case 7:
    case 8:
        if (h == edit && !closing)
            redraw(edit);
        return 0;
    case 0x200:
    case 0x201:
    case 0x202:
    case 0x215:
        click(h, msg, l);
        return 0;
    case 0x100:
        CHECK(h == edit, 30);
        if (w == 27)
            request_close();
        return 0;
    case 0x102:
        CHECK(h == edit && GetFocus() == h, 31);
        if (w == 13) {
            deliver();
            return 0;
        }
        if (w == 8 && entered)
            draft[--entered] = 0;
        else if (w >= 32 && w < 65535 && entered < Limit) {
            draft[entered++] = (W)w;
            draft[entered] = 0;
        }
        changed();
        return 0;
    case 0x10f:
        CHECK(h == edit, 32);
        edit_ime(l);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
static Word root_proc(H h, U msg, Word w, Word l) {
    switch (msg) {
    case 0x210:
        if ((W)w == 0x201)
            parent_press = 1;
        return 0;
    case 20:
        return 1;
    case 15:
        paint(h);
        return 0;
    case 0x111:
        command((H)l, (U)w);
        return 0;
    case 0x4a:
        return receive((H)w, (const Envelope *)l);
    case 0x20a:
        if (*previous) {
            history = (short)(w >> 16) > 0;
            redraw(incoming);
        }
        return 0;
    case 0x100:
        if (w == 27)
            request_close();
        return 0;
    case 16:
        closing = 1;
        CHECK(DestroyWindow(h), 33);
        return 0;
    case 2:
        PostQuitMessage(0);
        return 0;
    }
    return DEFAULT_ROOT(h, msg, w, l);
}
#include "paint.h"
static H child(H parent, U id, const W *text, int x, int y, int width, int height) {
    H h = CreateWindowExW(0, ChildName, text, 0x50000000, x, y, width, height, parent, (H)(Word)id,
                          instance, 0);
    CHECK(h && GetParent(h) == parent && GetDlgItem(parent, id) == h, 34);
    return h;
}
void start(void) {
    instance = GetModuleHandleW(0);
    static Class c;
    c.instance = instance;
#ifdef CP932_POSTCARD
    register_root(root_proc);
#else
    c.name = LOCAL;
    c.proc = root_proc;
    CHECK(RegisterClassW(&c), 1);
#endif
    c.name = ChildName;
    c.proc = child_proc;
    CHECK(RegisterClassW(&c), 2);
#ifdef CP932_POSTCARD
    window = create_root();
#else
    window = CreateWindowExW(0, LOCAL, LOCAL, 0x80000000, Origin, 28, 464, 328, 0, 0, instance, 0);
#endif
    CHECK(window, 3);
    compose = child(window, Compose, L"作成", 20, 66, 424, 104);
    edit = child(compose, Text, L"本文", 12, 36, 400, 54);
    erase = child(window, Clear, L"消去", 20, 178, 98, 36);
    mode = child(window, Mode, L"入力切替", 126, 178, 134, 36);
    send = child(window, Send, L"送信", 268, 178, 176, 36);
    incoming = child(window, Receive, L"受信", 20, 226, 424, 82);
#ifdef CP932_POSTCARD
    CHECK(IsWindowUnicode(edit), 55);
#endif
    set_mode(1);
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 4);
#ifndef _M_ARM64
    CHECK(SetForegroundWindow(window), 5);
#endif
    Message m;
    int ok;
    while ((ok = READ_NEXT(&m, 0, 0, 0)) > 0) {
        TranslateMessage(&m);
        DISPATCH_NEXT(&m);
    }
    ExitProcess(ok == 0 ? 0 : 6);
}
