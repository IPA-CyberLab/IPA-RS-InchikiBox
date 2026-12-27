// Two independent branches exchange orders. Each keeps its own draft.
#include "api.h"
static H instance, window, product, quantity;
static int live;
#include "paint.h"
#include "record.h"
static void status(const W *s) {
    if (live)
        CHECK(SetDlgItemTextW(window, Status, s), 10);
}
static void set_mode(void) {
    H im = ImmGetContext(product);
    int use = !!IsDlgButtonChecked(window, Kana);
    CHECK(im && ImmSetOpenStatus(im, use), 11);
    CHECK(!!ImmGetOpenStatus(im) == use && ImmReleaseContext(product, im), 12);
}
static void command(U id, U code, H source) {
    if (!live || !source || GetDlgItem(window, id) != source)
        return;
    if (id == Product || id == Quantity) {
        if (code == 0x300)
            status(L"編集中");
        return;
    }
    if (code)
        return;
    if (id == Kana) {
        set_mode();
        SetFocus(product);
    } else if (id == Collect || id == Deliver || id == Urgent) {
        status(L"編集中");
    } else if (id == Copy || id == Paste || id == Undo) {
        SetFocus(product);
        if (id == Copy) {
            U range = SendMessageW(product, 0xb0, 0, 0);
            if ((W)range == (range >> 16))
                SendMessageW(product, Select, 0, -1);
            Word bytes = SendMessageW(product, 0x301, 0, 0);
            status(bytes ? L"品名をコピーしました" : L"コピーできません");
        } else if (id == Paste) {
            SendMessageW(product, 0x302, 0, 0);
        } else {
            if (SendMessageW(product, 0xc6, 0, 0))
                SendMessageW(product, 0xc7, 0, 0);
            else
                status(L"取り消す入力がありません");
        }
    } else if (id == Send || id == Save) {
        Ticket t;
        U bytes = capture(&t);
        if (!bytes)
            status(L"品名と個数（1～99）を確認してください");
        else if (id == Save)
            status(save(&t, bytes) ? L"注文票を保存しました" : L"保存に失敗しました");
        else
            status(transmit(&t, bytes) ? OTHER L"に送信しました" : L"送信先が見つかりません");
    }
}
static Word root(H h, U m, Word w, Word l) {
    switch (m) {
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
    CHECK(SetDlgItemInt(window, Quantity, 1, 0) &&
              CheckRadioButton(window, Collect, Deliver, Collect),
          4);
    CHECK(CheckDlgButton(window, Kana, 1), 5);
    set_mode();
    const W *result = restore();
    live = 1;
    status(result);
}
static int shortcut(const Message *m) {
    if (m->msg != 256)
        return 0;
    H focus = GetFocus();
    if (m->wp == 27) {
        H peer = FindWindowW(PEER, 0);
        if (peer)
            CHECK(PostMessageW(peer, 16, 0, 0), 15);
        live = 0;
        CHECK(DestroyWindow(window), 16);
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
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ExitProcess(ok == 0 ? 0 : 8);
}
