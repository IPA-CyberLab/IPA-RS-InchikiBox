#include "api.h"
#include "events.h"
#include "storage.h"
#include "draw.h"

static void action(U n) {
    if (n == 0) {
        if (!archive && current->n)
            announce(save() ? L"全種類を作業記録.tsv に保存しました" : L"保存できませんでした");
    } else if (n == 1) {
        if (!restore()) {
            announce(L"保存した履歴を開けません");
            return;
        }
        archive = 1;
        filter = 3;
        list();
        announce(L"保存した履歴を表示中  F5 で戻る");
    } else if (n == 2) {
        if (visible)
            announce(copy_line() ? L"選択した本文をコピーしました" : L"コピーできませんでした");
    } else if (n == 3) {
        if (!read_log()) {
            announce(L"更新できませんでした");
            return;
        }
        archive = 0;
        filter = 3;
        list();
        announce(L"最新の記録を表示");
    }
}
static void click(int x, int y) {
    if (viewer) {
        if (x >= 16 && y >= 52 && y < 80 && (x - 16) / 86 < 4 && (x - 16) % 86 < 79) {
            filter = ((x - 16) / 86 + 3) % 4;
            list();
        } else if (x >= 16 && y >= 88 && y < 238) {
            U i = first + (y - 88) / 30;
            if (i < visible)
                choose(i);
        } else if (x >= 16 && y >= 247 && y < 279 && (x - 16) % 130 < 123)
            action((x - 16) / 130);
    } else {
        if (x >= 64 && y >= 52 && y < 82 && (x - 64) / 88 < 3 && (x - 64) % 88 < 80) {
            level = (x - 64) / 88;
            SetFocus(edit);
            redraw();
        } else if (x >= 18 && x < 396 && y >= 162 && y < 198)
            publish();
    }
}
static int key(U vk) {
    if (vk == 27) {
        SendMessageW(window, 16, 0, 0);
        return 1;
    }
    if (!viewer) {
        if (vk == 113) {
            level = (level + 1) % 3;
            redraw();
        } else if (vk == 13)
            publish();
        else
            return 0;
    } else if (vk == 114) {
        filter = (filter + 1) % 4;
        list();
    } else if (vk == 116)
        action(3);
    else if (vk == 38 && selection)
        choose(selection - 1);
    else if (vk == 40 && selection + 1 < visible)
        choose(selection + 1);
    else if (GetKeyState(17) < 0 && (vk == 'S' || vk == 'O' || vk == 'C'))
        action(vk == 'S' ? 0 : vk == 'O' ? 1 : 2);
    else
        return 0;
    return 1;
}
static Word root(H h, U msg, Word wp, Word lp) {
    if (msg == 36) {
        int *p = (int *)lp;
        p[6] = viewer ? 554 : 430;
        p[7] = 354;
        return 0;
    }
    if (msg == 15) {
        render(h);
        return 0;
    }
    if (msg == 16) {
        CHECK(SetEvent(wake[0]), 53);
        live = 0;
        CHECK(DestroyWindow(h), 54);
        return 0;
    }
    if (msg == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (live && msg == 0x202) {
        click((short)lp, (short)(lp >> 16));
        return 0;
    }
    if (live && msg == 5 && wp != 1)
        redraw();
    return DefWindowProcW(h, msg, wp, lp);
}
static void create(void) {
    static Class c;
    c.instance = GetModuleHandleW(0);
    c.proc = root;
    c.name = L"作業記録";
    CHECK(RegisterClassW(&c), 55);
    wake[0] = CreateEventW(0, 1, 0, L"作業記録の終了");
    wake[1] = CreateEventW(0, 0, 0, L"作業記録の更新");
    CHECK(wake[0] && wake[1], 56);
    if (viewer) {
        events = OpenEventLogW(0, L"Application");
        CHECK(events && NotifyChangeEventLog(events, wake[1]), 57);
        filter = 3;
        CHECK(read_log(), 58);
        list();
        status = L"上下キーで選択  保存は全種類が対象";
    } else {
        events = RegisterEventSourceW(0, source);
        CHECK(events, 59);
        status = L"本文を入力して Enter";
    }
    window =
        CreateWindowExW(0, c.name, viewer ? L"作業記録  /  履歴" : L"作業記録  /  入力", 0x00cf0000,
                        viewer ? 456 : 14, 14, viewer ? 554 : 430, 354, 0, 0, c.instance, 0);
    CHECK(window, 60);
    if (!viewer) {
        edit = CreateWindowExW(0, L"EDIT", L"", 0x50010080, 18, 118, 378, 32, window, (H)101,
                               c.instance, 0);
        CHECK(edit, 61);
        SendMessageW(edit, 0xd3, 3, 0x70007);
        SendMessageW(edit, 0xc5, Limit, 0);
    }
    live = 1;
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 62);
    if (!viewer) {
        CHECK(SetForegroundWindow(window), 63);
        SetFocus(edit);
    }
}
void start(void) {
    const W *cmd = GetCommandLineW();
    U n = length(cmd);
    CHECK(n >= 3 && cmd[n - 2] == ' ', 64);
    viewer = cmd[n - 1] - '1';
    CHECK(viewer < 2, 65);
    create();
    while (live) {
        U handles = 1 + viewer;
        U i = MsgWaitForMultipleObjectsEx(handles, wake, 0xffffffffu, 0x4ff, 4);
        if (!i) {
            SendMessageW(window, 16, 0, 0);
            break;
        }
        if (viewer && i == 1) {
            observe();
            continue;
        }
        CHECK(i == handles, 66);
        Message msg;
        while (live && PeekMessageW(&msg, 0, 0, 0, 1)) {
            if (msg.msg == 18)
                break;
            if (msg.msg == 256 && key(msg.wp))
                continue;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    CHECK(viewer ? CloseEventLog(events) : DeregisterEventSource(events), 67);
    CHECK(CloseHandle(wake[0]) && CloseHandle(wake[1]), 68);
    ExitProcess(0);
}
