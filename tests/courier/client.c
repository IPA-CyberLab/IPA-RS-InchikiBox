#include "api.h"
static int kana;
static void redraw(void) {
    if (live)
        CHECK(InvalidateRect(window, 0, 0) && UpdateWindow(window), 51);
}
#include "storage.h"
#include "transport.h"
#include "paint.h"
static void change_mode(void) {
    H context = ImmGetContext(edit);
    CHECK(context && ImmSetOpenStatus(context, !kana), 52);
    kana = !!ImmGetOpenStatus(context);
    CHECK(ImmReleaseContext(edit, context), 53);
    SetFocus(edit);
    feedback = kana ? L"かな入力" : L"英字入力";
}
static void publish(void) {
    if (!write_card())
        feedback = L"保存できませんでした";
    else if (!record.draft[0])
        feedback = L"本文を入力してください";
    else if (!transmit(Notice, record.issued + 1, record.draft))
        feedback = L"送信できませんでした";
    else {
        record.issued++;
        copy_text(record.sent, record.draft);
        feedback = write_card() ? OTHER L"に送りました" : L"送信済み　保存失敗";
    }
    redraw();
}
static void confirm(void) {
    if (!record.received || record.received == record.read)
        return;
    if (transmit(Seen, record.received, L"")) {
        record.read = record.received;
        feedback = write_card() ? L"確認を返信しました" : L"確認済み　保存失敗";
    } else
        feedback = L"返信できませんでした";
    redraw();
}
static void clicked(int x, int y) {
    if (y >= 126 && y < 156) {
        if (x >= 20 && x < 100)
            change_mode();
        else if (x >= 110 && x < 190) {
            CHECK(SetWindowTextW(edit, L""), 54);
            SetFocus(edit);
            feedback = L"下書きを消去しました";
        } else if (x >= 270 && x < 350)
            feedback = write_card() ? L"下書きを保存しました" : L"保存できませんでした";
        else if (x >= 360 && x < 444) {
            publish();
            return;
        } else
            return;
        redraw();
    } else if (y >= 209 && y < 239 && x >= 344 && x < 428)
        confirm();
}
static Word root(H h, U m, Word w, Word l) {
    if (m == 20)
        return 1;
    if (m == 15) {
        paint(h);
        return 0;
    }
    if (m == 16) {
        if (live)
            CHECK(write_card(), 55);
        live = 0;
        CHECK(DestroyWindow(h), 56);
        return 0;
    }
    if (m == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (live && m == 0x201) {
        clicked((short)l, (short)(l >> 16));
        return 0;
    }
    if (live && m == 0x111 && (H)l == edit && (w >> 16) == 0x300) {
        feedback = L"編集中";
        redraw();
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void open_window(void) {
    static Class c;
    instance = GetModuleHandleW(0);
    c.instance = instance;
    c.proc = root;
    c.name = BOARD;
    CHECK(RegisterClassW(&c), 61);
    feedback = restored ? L"前回の記録を開きました" : L"本文を入力して送信してください";
    window = CreateWindowExW(0, BOARD, BOARD, 0x80000000, Origin, 20, 464, 344, 0, 0, instance, 0);
    CHECK(window, 62);
    edit = CreateWindowExW(0, L"EDIT", record.draft, 0x50010180, 20, 86, 424, 31, window,
                           (H)(Word)Body, instance, 0);
    CHECK(edit && GetDlgItem(window, Body) == edit, 63);
    SendMessageW(edit, SetMargins, 3, 0x80008);
    SendMessageW(edit, LimitText, Units, 0);
    live = 1;
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 64);
#ifndef _M_ARM64
    CHECK(SetForegroundWindow(window), 65);
    SetFocus(edit);
#endif
}
static void handle_gui(void) {
    Message m;
    while (live && PeekMessageW(&m, 0, 0, 0, 1)) {
        if (m.msg == 18) {
            live = 0;
            break;
        }
        if (m.msg == 256) {
            if (m.wp == 27) {
                SendMessageW(window, 16, 0, 0);
                break;
            }
            if (GetKeyState(17) < 0) {
                if (m.wp == 'S') {
                    clicked(280, 132);
                    continue;
                }
                if (m.wp == 13) {
                    publish();
                    continue;
                }
            }
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}
void start(void) {
    read_card();
    connect_pair();
    open_window();
    request_input();
    while (live) {
        if (offline) {
            SendMessageW(window, 16, 0, 0);
            break;
        }
        H wait[2] = {inbox.event, outbox.event};
        U count = 1 + writing;
        U which = MsgWaitForMultipleObjectsEx(count, wait, 0xffffffffu, 0x4ff, 4);
        if (which == 0)
            receive_input();
        else if (which == count)
            handle_gui();
        else if (which == 1 && writing)
            sent_packet();
        else
            ExitProcess(66);
    }
    close_pair();
    ExitProcess(0);
}
