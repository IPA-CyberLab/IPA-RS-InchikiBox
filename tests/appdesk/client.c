// A Win32 launcher. Each command names one of the operator's reviewed PEs.
#include "api.h"
enum { App = Home, X = 116, Y = 29, Width = 792, Height = 326 };
static H processes[4], wake[4];
static int visible[4], selected = Paper, problem;
#include "links.h"
static const W *const details[] = {0, L"文章を入力して保存", L"計算結果をコピー",
                                   L"日付を選んでコピー"};
static const U theme[] = {0, 0x16605a, 0x224779, 0x773c59};
static const U tint[] = {0, 0xc2edda, 0xcddffa, 0xf4d5da};
static const U tab[] = {0, 0x60c6a9, 0x76a9e4, 0xe89b95};
static const U dark = 0x183249, paper = 0xfffdf6;
static void symbol(H dc, int x, int y, int item) {
    U ink = theme[item];
    block(dc, x + 4, y + 5, 44, 46, tab[item]);
    block(dc, x, y, 44, 46, ink);
    if (item == Paper) {
        block(dc, x + 8, y + 4, 32, 37, paper);
        block(dc, x + 14, y + 12, 19, 3, ink);
        block(dc, x + 14, y + 19, 19, 2, tab[item]);
        block(dc, x + 14, y + 25, 14, 2, tab[item]);
        for (int i = 0; i < 4; i++)
            block(dc, x - 2, y + 8 + 8 * i, 7, 3, 0xefa949);
        block(dc, x + 31, y + 32, 9, 9, 0xffca76);
    } else if (item == Calculator) {
        block(dc, x + 5, y + 5, 34, 10, paper);
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                block(dc, x + 6 + 11 * j, y + 19 + 8 * i, 9, 6, j == 2 ? 0xffca76 : paper);
    } else {
        block(dc, x + 3, y + 12, 38, 30, paper);
        for (int j = 0; j < 2; j++)
            block(dc, x + 9 + 20 * j, y - 4, 6, 12, 0xffca76);
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 4; j++)
                block(dc, x + 7 + 8 * j, y + 17 + 8 * i, 5, 5, i == 1 && j == 2 ? ink : tab[item]);
    }
}
#include "rename.h"
static int wide(Rect r) {
    return r.right >= 724 && r.bottom >= 255;
}
static void paint(H dc, Rect r) {
    if (field) {
        paint_label(dc, r);
        return;
    }
    int large = wide(r);
    int left = large ? (r.right - 724) / 2 : 0;
    int top = large ? (r.bottom - 254) / 2 : 0;
    block(dc, 0, 0, r.right, r.bottom, large ? 0xeff1e9 : 0x142b3c);
    if (large) {
        block(dc, 0, 0, r.right, top + 77, dark);
        block(dc, left, top + 5, 5, 26, 0xffca76);
        text(dc, left + 18, top + 10, L"InchikiBox    /    デスクトップ", paper);
        text(dc, left + 505, top + 10, L"アプリを選んでください", 0xb6eadd);
    } else {
        text(dc, 15, 13, L"InchikiBox", paper);
        text(dc, 146, 13, ARCH, 0x92dbcb);
    }
    for (int i = 1; i <= 3; i++) {
        int x = large ? left + (i - 1) * 246 : 8;
        int y = large ? top + 50 : 42 + (i - 1) * 78;
        int w = large ? 232 : 196;
        int h = large ? 158 : 70;
        U ink = theme[i];
        int ty = large ? 94 : 13;
        block(dc, x + 2, y + 3, w, h, large ? 0xcbd4ce : 0x0c1d2b);
        block(dc, x, y, w, h, pressed == i ? tint[i] : paper);
        block(dc, x, y, w, 4, selected == i ? 0xf7b756 : tab[i]);
        if (large) {
            block(dc, x, y + 4, w, 76, tint[i]);
            block(dc, x + 14, y + 17, 26, 25, ink);
            W number[] = {'0' + i, 0};
            text(dc, x + 23, y + 22, number, paper);
            symbol(dc, x + 92, y + 18, i);
            text(dc, x + 15, y + 124, details[i], ink);
        } else
            symbol(dc, x + 11, y + 12, i);
        int tx = large ? 15 : 70;
        text(dc, x + tx, y + ty, broken[i] ? label[i] : captions[i], dark);
        const W *action = broken[i]      ? L"読込失敗"
                          : problem == i ? L"起動失敗"
                          : visible[i]   ? L"表示"
                                         : L"開く";
        if (large) {
            block(dc, x + 158, y + 89, 62, 26, ink);
            text(dc, x + 158 + (problem == i || broken[i] ? 0 : 15), y + 94, action, paper);
        } else {
            W key[] = {'0' + i, 0};
            text(dc, x + tx, y + 40, key, ink);
            text(dc, x + tx + 20, y + 40, action, ink);
            if (visible[i])
                block(dc, x + 172, y + 44, 10, 10, ink);
        }
    }
    if (large) {
        text(dc, left, top + 228, L"1  2  3   または   矢印 + Enter", dark);
        block(dc, left + 322, top + 221, 126, 30,
              pressed == Rename ? tab[selected] : tint[selected]);
        text(dc, left + 339, top + 228, L"F2  表示名", theme[selected]);
        text(dc, left + 500, top + 228, L"Esc で机を終了", dark);
        text(dc, left + 669, top + 228, ARCH, dark);
    } else {
        text(dc, 15, 282, L"1  2  3    Esc  終了", 0xc4e8df);
    }
}
static int hit(int x, int y) {
    Rect r = area();
    if (field)
        return edit_hit(x, y, r);
    int large = wide(r);
    if (large && contains(x, y, (r.right - 724) / 2 + 322, (r.bottom - 254) / 2 + 221, 126, 30))
        return Rename;
    for (int i = 1; i <= 3; i++) {
        int left = large ? (r.right - 724) / 2 + (i - 1) * 246 : 8;
        int top = large ? (r.bottom - 254) / 2 + 50 : 42 + (i - 1) * 78;
        if (contains(x, y, left, top, large ? 232 : 196, large ? 158 : 70))
            return i;
    }
    return 0;
}
static void choose(int which) {
    if (which == Rename) {
        rename_card();
        return;
    }
    if (which == Apply || which == Cancel) {
        end_rename(which == Apply);
        return;
    }
    if (which < Paper || which > Month || field)
        return;
    selected = which;
    if (broken[which])
        return;
    problem = 0;
    if (IsZoomed(window))
        ShowWindow(window, 9);
    if (wide(area()))
        CHECK(SetWindowPos(window, 0, 14, tall ? 6 : 16, 228, 352, 0x14), 20);
    if (processes[which]) {
        CHECK(SetEvent(wake[which]), 21);
        return;
    }
    processes[which] = launch_card(which);
    if (!processes[which])
        problem = which;
}
static int shortcut(Word key, int ctrl) {
    if (field) {
        if (key == 13 || (ctrl && key == 'S'))
            end_rename(1);
        else if (key == 27)
            end_rename(0);
        else
            return 0;
        return 1;
    }
    if (ctrl)
        return 0;
    if (key == 0x71)
        rename_card();
    else if (key >= '1' && key <= '3')
        choose(key - '0');
    else if (key == 13 || key == 32)
        choose(selected);
    else if (key == 9 || key == 39 || key == 40)
        selected = selected % 3 + 1;
    else if (key == 37 || key == 38)
        selected = (selected + 1) % 3 + 1;
    else
        return 0;
    return 1;
}
static int custom(U event, Word w, Word l) {
    if (field && event == 5 && w != 1) {
        LabelLayout g = label_layout(area());
        CHECK(SetWindowPos(field, 0, g.x, g.top + 76, 176, 32, 0x14), 30);
        refresh();
    }
    if (field && event == 6) {
        DefWindowProcW(window, event, w, l);
        if ((W)w && !(w >> 16))
            SetFocus(field);
        return 1;
    }
    if (field && event == 0x111 && (H)l == field && (W)(w >> 16) == 0x300 && warning) {
        warning = 0;
        refresh();
        return 1;
    }
    if ((event != Arrived && event != Departed) || w < 1 || w > 3 || !processes[w])
        return 0;
    H peer = FindWindowW(classes[w], 0);
    if (event == Arrived && peer && peer == (H)l) {
        visible[w] = 1;
        // An intervening input may legitimately have changed the foreground.
        SetForegroundWindow(peer);
    } else if (event == Departed && !peer) {
        visible[w] = 0;
        if (!IsIconic(window))
            SetForegroundWindow(window);
    }
    refresh();
    return 1;
}
static void setup(void) {
    CHECK(!CoInitializeEx(0, 2), 26);
    for (int i = 1; i <= 3; i++) {
        broken[i] = !card(i, 1, 0);
        wake[i] = CreateEventW(0, 0, 0, events[i]);
        CHECK(wake[i], 23);
    }
}
static void finish(void) {
    for (int i = 1; i <= 3; i++) {
        if (processes[i]) {
            U code;
            CHECK(!WaitForSingleObject(processes[i], 4000) &&
                      GetExitCodeProcess(processes[i], &code) && CloseHandle(processes[i]),
                  24);
            if (code)
                ExitProcess(code);
        }
        CHECK(CloseHandle(wake[i]), 25);
    }
    CoUninitialize();
}
#define DESK_CAPTIONS
#include "loop.h"
