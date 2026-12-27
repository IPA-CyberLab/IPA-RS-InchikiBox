#include "api.h"
#include "storage.h"
#include "exercise.h"
#include "actions.h"
#include "paint.h"

static void toggle_input(void) {
    H target = GetFocus() == caption ? caption : line;
    H context = ImmGetContext(target);
    CHECK(context && ImmSetOpenStatus(context, !kana), 50);
    kana = !!ImmGetOpenStatus(context);
    CHECK(ImmReleaseContext(target, context), 51);
    SetFocus(target);
    feedback = kana ? L"かな入力" : L"英字入力";
    redraw();
}
static void clicked(int x, int y) {
    if (y >= 58 && y < 88) {
        if ((archived && x >= 20 && x < 96) || (!archived && x >= 102 && x < 178))
            action = Switch;
    } else if (y >= 270 && y < 300) {
        if (x >= 20 && x < 96)
            action = Blank;
        else if (x >= 102 && x < 178)
            action = Transfer;
        else if (x >= 200 && x < 290)
            toggle_input();
        else if (x >= 297 && x < 444)
            action = Reload;
    } else if (y >= 95 && y < 125 && x >= 364 && x < 444)
        action = Rename;
    else if (y >= 207 && y < 237) {
        if (x >= 200 && x < 300)
            action = Keep;
        else if (x >= 307 && x < 444)
            action = Duplicate;
    }
}
static Word root(H h, U m, Word w, Word l) {
    if (m == 20)
        return 1;
    if (m == 15) {
        paint(h);
        return 0;
    }
    if (m == 16) {
        CHECK(SetEvent(closing), 52);
        live = 0;
        CHECK(DestroyWindow(h), 53);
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
    if (live && !loading && m == 0x111) {
        if ((H)l == rows && (w >> 16) == 1)
            action = ReadRow;
        if (((H)l == caption || (H)l == line) && (w >> 16) == 0x300) {
            discard = 0;
            dirty = 1;
            feedback = L"編集中";
            redraw();
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static H edit(U id, int y, int width, int units) {
    H control = CreateWindowExW(0, L"EDIT", L"", 0x50010180, 200, y, width, 30, window, (H)(Word)id,
                                instance, 0);
    CHECK(control && GetDlgItem(window, id) == control, 54);
    SendMessageW(control, SetMargins, 3, 0x80008);
    SendMessageW(control, LimitText, units, 0);
    return control;
}
static void open_window(void) {
    static Class c;
    c.instance = instance = GetModuleHandleW(0);
    c.proc = root;
    c.name = TITLE;
    CHECK(RegisterClassW(&c), 55);
    feedback = L"一覧から選ぶか文書名を入力";
    window = CreateWindowExW(0, TITLE, TITLE, 0x80000000, Origin, 20, 464, 344, 0, 0, instance, 0);
    CHECK(window, 56);
    rows = CreateWindowExW(0, L"LISTBOX", L"", 0x50010101, 20, 95, 158, 168, window, (H)(Word)Rows,
                           instance, 0);
    CHECK(rows && !list(RowHeight, 0, 28), 57);
    caption = edit(Caption, 95, 157, MaxTitle);
    line = edit(Line, 164, 244, MaxLine);
    refresh();
    live = 1;
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 58);
#ifndef _M_ARM64
    CHECK(SetForegroundWindow(window), 59);
    SetFocus(caption);
#endif
}
static int shortcut(Word key) {
    if (key == 27) {
        SendMessageW(window, 16, 0, 0);
        return 1;
    }
    if (key == 9) {
        SetFocus(GetFocus() == caption ? line : caption);
        return 1;
    }
    if (key == 116) {
        action = Reload;
        return 1;
    }
    if (GetKeyState(17) >= 0)
        return 0;
    if (key == 'S')
        action = GetKeyState(16) < 0 ? Keep : Duplicate;
    else if (key == 'N')
        action = Blank;
    else
        return 0;
    return 1;
}
static void operate(void) {
    Message m;
    H handles[2] = {closing, changes};
    while (live) {
        U which = MsgWaitForMultipleObjectsEx(2, handles, 0xffffffffu, 0x4ff, 4);
        if (!which) {
            SendMessageW(window, 16, 0, 0);
            break;
        }
        if (which == 1) {
            CHECK(FindNextChangeNotification(changes), 60);
            refresh();
            continue;
        }
        CHECK(which == 2, 61);
        while (live && PeekMessageW(&m, 0, 0, 0, 1)) {
            if (m.msg == 18) {
                live = 0;
                break;
            }
            if (m.msg != 256 || !shortcut(m.wp)) {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            // Wait for the mutex only after returning from the callback.
            if (live && action) {
                U todo = action;
                action = 0;
                perform(todo);
            }
        }
    }
}
void start(void) {
    initialize();
    if (argument(L"--write"))
        check_storage(1);
    else if (argument(L"--read"))
        check_storage(0);
    else {
        open_window();
        operate();
    }
    CHECK(FindCloseChangeNotification(changes), 62);
    close_handle(closing);
    close_handle(mutex);
    ExitProcess(0);
}
