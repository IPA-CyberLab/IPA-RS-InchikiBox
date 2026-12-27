#include "api.h"
#include "store.h"
#include "actions.h"
#include "draw.h"
#ifdef CARD_CONTEXT
#include "../cardpopup/context.h"
#endif
static Word root(H h, U msg, Word w, Word l) {
    if (msg == 36) {
        int *p = (int *)l;
        p[6] = 466;
        p[7] = 315;
        return 0;
    }
    if (msg == 15) {
        render(h);
        return 0;
    }
    if (msg == 16) {
        CHECK(SetEvent(closing), 67);
        live = 0;
        CHECK(DestroyWindow(h), 68);
        return 0;
    }
    if (msg == 2) {
        PostQuitMessage(0);
        return 0;
    }
#ifdef CARD_RESOURCES
    if (live && inside)
        check_tracking(msg, (H)w, l);
#endif
#ifdef CARD_CONTEXT
    if (live && (msg == 0x205 || msg == ColorDrop || msg == EditDrop)) {
        context_card(h, msg, l);
        return 0;
    }
#endif
    if (live && msg == 0x211) {
        CHECK(!inside, 69);
        inside = 1;
    }
    if (live && msg == 0x212) {
        CHECK(inside, 70);
        inside = 0;
    }
    if (live && msg == 0x116 && (H)w == bar) {
        CHECK(EnableMenuItem(bar, TakeCard, received ? 0 : 1) != -1, 71);
        return 0;
    }
    if (live && msg == 0x117) {
        init_popup((H)w);
        return 0;
    }
    if (live && msg == 0x126) {
        CHECK((H)l == edit_menu && w < 5, 72);
        action(GetMenuItemID((H)l, w));
        return 0;
    }
    if (live && msg == 0x111) {
        if (!l) {
            CHECK(w < SelectAll || w > ClearLine, 73);
            action((W)w);
        } else if ((H)l == edit && (w >> 16) == 0x300 && !loading) {
            status = L"未保存";
            refresh();
        }
        return 0;
    }
    if (live && msg == Received) {
        CHECK(w == (self ^ 1) && !l && read_card(self ^ 1, &letter), 74);
        received = 1;
        refresh();
        return 0;
    }
    if (live && msg == 5 && w != 1) {
        refresh();
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
static void create(void) {
    static Class c;
    c.instance = GetModuleHandleW(0);
    c.proc = root;
    c.name = class_name;
#ifdef CARD_RESOURCES
    c.menu = (const W *)150;
#endif
    CHECK(RegisterClassW(&c), 75);
    closing = CreateEventW(0, 1, 0, L"交換カードの終了");
    CHECK(closing, 76);
#ifndef CARD_RESOURCES
    make_menus();
#endif
    status = L"準備中";
    main_window = CreateWindowExW(0, c.name, names[self], 0x00cf0000, self ? 525 : 17, 20, 482, 344,
                                  0, bar, c.instance, 0);
#ifdef CARD_RESOURCES
    open_resources(c.instance);
#endif
    CHECK(main_window && GetMenu(main_window) == bar && GetSubMenu(bar, 1) == edit_menu, 77);
    Rect r;
    CHECK(GetClientRect(main_window, &r) && r.right >= 444 && r.bottom >= 244, 78);
    edit = CreateWindowExW(0, L"EDIT", L"", 0x50010080, 18, 85, 430, 32, main_window,
                           (H)(Word)Input, c.instance, 0);
    CHECK(edit, 79);
    SendMessageW(edit, SetMargins, 3, 0x70007);
    SendMessageW(edit, LimitText, Letters, 0);
    load_card();
    live = 1;
    ShowWindow(main_window, 8);
    CHECK(UpdateWindow(main_window), 80);
#ifdef CARD_RESOURCES
    for (U i = 0; i < 5; ++i)
        check_item(i);
#endif
    if (!self) {
        CHECK(SetForegroundWindow(main_window), 81);
        SetFocus(edit);
    }
}
void start(void) {
    const W *cmd = GetCommandLineW();
    U n = length(cmd);
    CHECK(n >= 3 && cmd[n - 2] == ' ', 82);
    self = cmd[n - 1] - '1';
    CHECK(self < 2, 83);
    palette = self;
    create();
    while (live) {
        U choice = MsgWaitForMultipleObjectsEx(1, &closing, 0xffffffffu, 0x4ff, 4);
        if (!choice) {
            SendMessageW(main_window, 16, 0, 0);
            break;
        }
        CHECK(choice == 1, 84);
        Message msg;
        while (live && PeekMessageW(&msg, 0, 0, 0, 1)) {
            if (msg.msg == 18)
                break;
            if (msg.msg == 256 && msg.wp == 27) {
                SendMessageW(main_window, 16, 0, 0);
                break;
            }
#ifdef CARD_RESOURCES
#ifdef CARD_CONTEXT
            if (msg.msg == 256 && (msg.wp == 113 || msg.wp == 114)) {
                SendMessageW(main_window, msg.wp == 113 ? ColorDrop : EditDrop, 0, 0);
                continue;
            }
#endif
            if (TranslateAcceleratorW(main_window, shortcuts, &msg))
                continue;
#endif
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    CHECK(!IsMenu(bar) && !IsMenu(file_menu) && !IsMenu(edit_menu) && !IsMenu(view_menu), 85);
#ifdef CARD_RESOURCES
    CHECK(DestroyAcceleratorTable(shortcuts), 96);
#endif
    CHECK(CloseHandle(closing), 86);
    ExitProcess(0);
}
