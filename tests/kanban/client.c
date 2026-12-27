#include "api.h"
#include "board.h"
#include "paint.h"

static void choose(U index) {
    const Column *c = board.column + lane;
    if (index < c->count) {
        chosen = c->cards[index].id;
        tip = L"項目を選択";
        confirmation = 0;
        redraw();
    }
}
static void click(int x, int y) {
    if (y >= 62 && y < 220 && x >= 12 && x < 224 && (y - 62) % 41 < 35)
        choose((y - 62) / 41);
    else if (y >= 231 && y < 259 && x >= 171 && x < 224)
        action = Add;
    else if (y >= 270 && y < 298 && x >= 12 && x < 224) {
        if (x < 61 && lane)
            action = Back;
        else if (x >= 66 && x < 115 && lane + 1 < Columns)
            action = Advance;
        else if (x >= 120 && x < 169)
            action = Prioritize;
        else if (x >= 174)
            action = Remove;
    } else if (y >= 312 && y < 340 && x >= 171 && x < 224) {
        H context = ImmGetContext(entry);
        CHECK(context && ImmSetOpenStatus(context, !kana), 60);
        kana = !!ImmGetOpenStatus(context);
        CHECK(ImmReleaseContext(entry, context), 61);
        SetFocus(entry);
        redraw();
    }
}
static Word root(H h, U msg, Word w, Word l) {
    if (msg == 20)
        return 1;
    if (msg == 15) {
        paint(h);
        return 0;
    }
    if (msg == 16) {
        CHECK(SetEvent(closing), 62);
        live = 0;
        CHECK(DestroyWindow(h), 63);
        return 0;
    }
    if (msg == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (live && msg == 0x201) {
        click((short)l, (short)(l >> 16));
        return 0;
    }
    if (live && msg == 0x111 && (H)l == entry && (w >> 16) == 0x300) {
        confirmation = 0;
        tip = L"入力中";
        redraw();
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
static void create_window(void) {
    static Class c;
    c.instance = GetModuleHandleW(0);
    c.proc = root;
    c.name = L"仕事の流れ";
    CHECK(RegisterClassW(&c), 64);
    tip = L"自動更新";
    window = CreateWindowExW(0, c.name, titles[lane], 0x80000000, 16 + 252 * lane, 20, 236, 344, 0,
                             0, c.instance, 0);
    CHECK(window, 65);
    entry = CreateWindowExW(0, L"EDIT", L"", 0x50010180, 13, 230, 151, 30, window, (H)(Word)Entry,
                            c.instance, 0);
    CHECK(entry && GetDlgItem(window, Entry) == entry, 66);
    SendMessageW(entry, SetMargins, 3, 0x70007);
    SendMessageW(entry, LimitText, Letters, 0);
    live = 1;
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 67);
    if (!lane) {
        CHECK(SetForegroundWindow(window), 68);
        SetFocus(entry);
    }
}
static void perform(U op) {
    Card draft = {0};
    if (op == Remove && chosen && confirmation != chosen) {
        tip = L"削除しますか";
        confirmation = chosen;
    } else {
        confirmation = 0;
        if (op == Add && (!GetDlgItemTextW(window, Entry, draft.text, Letters + 1) ||
                          !valid_label(draft.text))) {
            tip = L"項目名を入力";
            SetFocus(entry);
        } else if (change(op, &draft) && op == Add) {
            const W *message = tip;
            CHECK(SetWindowTextW(entry, L""), 69);
            SetFocus(entry);
            tip = message;
        }
    }
    redraw();
}
static int shortcut(Word k) {
    if (k == 27)
        SendMessageW(window, 16, 0, 0);
    else if (k == 13)
        action = Add;
    else if (k == 38 || k == 40) {
        U pos = position(&board.column[lane], chosen);
        choose(k == 40 ? pos + 1 : pos - 1);
    } else if (GetKeyState(0x11) < 0 && (k == 37 || k == 39 || k == 'D' || k == 'U')) {
        if (k == 37 && lane)
            action = Back;
        if (k == 39 && lane + 1 < Columns)
            action = Advance;
        if (k == 'D')
            action = Remove;
        if (k == 'U')
            action = Prioritize;
    } else
        return 0;
    return 1;
}
static void operate(void) {
    H watches[] = {closing, changes};
    Message m;
    while (live) {
        U which = MsgWaitForMultipleObjectsEx(2, watches, 0xffffffffu, 0x4ff, 4);
        if (!which) {
            SendMessageW(window, 16, 0, 0);
            break;
        }
        if (which == 1) {
            listen();
            refresh();
            redraw();
            continue;
        }
        CHECK(which == 2, 70);
        while (live && PeekMessageW(&m, 0, 0, 0, 1)) {
            if (m.msg == 18) {
                live = 0;
                break;
            }
            if (m.msg != 256 || !shortcut(m.wp)) {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            if (live && action) {
                U op = action;
                action = 0;
                perform(op);
            }
        }
    }
}
void start(void) {
    const W *command = GetCommandLineW();
    U n = length(command);
    CHECK(n >= 3 && command[n - 2] == ' ', 71);
    lane = command[n - 1] - '1';
    CHECK(lane < Columns, 72);
    open_board();
    create_window();
    operate();
    close_board();
    ExitProcess(0);
}
