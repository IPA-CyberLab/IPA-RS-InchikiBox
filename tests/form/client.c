// Two independent branches exchange orders. Each keeps its own draft.
#include "order.h"
static Word root(H h, U m, Word w, Word l) {
    switch (m) {
#ifdef DIALOG_KEYS
    case 0x400: // DM_GETDEFID
        return 0x534b0000 | Send;
#endif
    case 0x111:
        command((W)w, (W)(w >> 16), (H)l);
        return 0;
    case 0x4a:
        return live ? receive((H)w, (const Envelope *)l) : 0;
    case 20:
        return 1;
    case 15:
        paint(h);
        return 0;
    case 16:
        live = 0;
        CHECK(DestroyWindow(h), 9);
        return 0;
    case 2:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static H child(U id, const W *cls, const W *title, U style, int x, int y, int w, int h) {
    H item = CreateWindowExW(0, cls, title, 0x50000000 | style, x, y, w, h, window, (H)(Word)id,
                             instance, 0);
    CHECK(item && GetDlgItem(window, id) == item, 40 + id);
    return item;
}
static H button(U id, const W *title, U style, int x, int y, int width, int height) {
    return child(id, L"BUTTON", title, style, x, y, width, height);
}
static void controls(void) {
    child(NameLabel, L"STATIC", L"品名", 0, 20, 60, 133, 18);
    child(CountLabel, L"STATIC", L"個数", 0, 366, 60, 78, 18);
    product = child(Product, L"EDIT", L"", Tab | Group | 0x180, 20, 81, 330, 32);
    quantity = child(Quantity, L"EDIT", L"", Tab | 0x2081, 366, 81, 78, 32);
    SendMessageW(product, SetMargins, 3, 0x80008);
    SendMessageW(product, LimitText, Limit, 0);
    SendMessageW(quantity, LimitText, 2, 0);
    button(Collect, L"店頭", Tab | Group | AutoRadio, 20, 121, 80, 30);
    button(Deliver, L"配送", AutoRadio, 108, 121, 80, 30);
    button(Urgent, L"至急", Tab | Group | AutoCheck, 208, 121, 80, 30);
    button(Kana, L"かな入力", Tab | AutoCheck, 342, 121, 102, 30);
    button(Copy, L"コピー", Tab | Group, 20, 162, 68, 34);
    button(Paste, L"貼り付け", Tab, 96, 162, 80, 34);
    button(Undo, L"元に戻す", Tab, 184, 162, 80, 34);
    button(Save, L"保存", Tab, 272, 162, 64, 34);
    button(Send, L"送信", Tab | 1, 344, 162, 100, 34);
    child(Status, L"STATIC", L"", 0x200, 20, 201, 424, 30);
    child(Result, L"STATIC", L"まだ届いていません", 0x200, 20, 274, 424, 26);
    open_order();
}
static int shortcut(const Message *m) {
    if (m->msg != 256)
        return 0;
#ifndef DIALOG_KEYS
    H focus = GetFocus();
#endif
    if (m->wp == 27) {
        H peer = other_branch();
        if (peer)
            CHECK(PostMessageW(peer, 16, 0, 0), 15);
        live = 0;
        CHECK(DestroyWindow(window), 16);
#ifndef DIALOG_KEYS
    } else if (m->wp == 9) {
        H next = GetNextDlgTabItem(window, focus == window ? 0 : focus, GetKeyState(16) < 0);
        if (next) {
            SetFocus(next);
            if (next == product || next == quantity)
                SendMessageW(next, Select, 0, -1);
        }
    } else if ((m->wp == 37 || m->wp == 39) &&
               (focus == GetDlgItem(window, Collect) || focus == GetDlgItem(window, Deliver))) {
        H next = GetNextDlgGroupItem(window, focus, m->wp == 37);
        if (next) {
            SetFocus(next);
            SendMessageW(next, Click, 0, 0);
        }
    } else if (m->wp == 13) {
        SendMessageW(GetDlgItem(window, Send), Click, 0, 0);
#endif
    } else if (m->wp == 'S' && GetKeyState(17) < 0) {
        SendMessageW(GetDlgItem(window, Save), Click, 0, 0);
    } else
        return 0;
    return 1;
}
void start(void) {
    instance = GetModuleHandleW(0);
    static Class c;
    c.instance = instance;
    c.name = LOCAL;
    c.proc = root;
    CHECK(RegisterClassW(&c), 1);
    window = CreateWindowExW(0, LOCAL, LOCAL, 0x80000000, Origin, 28, 464, 328, 0, 0, instance, 0);
    CHECK(window, 2);
    controls();
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 6);
#ifndef _M_ARM64
    CHECK(SetForegroundWindow(window), 7);
    SetFocus(product);
#endif
    int ok;
    Message m;
    while ((ok = GetMessageW(&m, 0, 0, 0)) > 0) {
        if (shortcut(&m))
            continue;
#ifdef DIALOG_KEYS
        if (IsDialogMessageW(window, &m))
            continue;
#endif
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ExitProcess(ok == 0 ? 0 : 8);
}
