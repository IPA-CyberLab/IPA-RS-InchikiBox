#include "api.h"
#include "store.h"
#include "draw.h"

static void check_layout(void) {
    Info info;
    Place p;
    info.length = sizeof info;
    p.length = sizeof p;
    CHECK(GetWindowInfo(sheet, &info) && GetWindowPlacement(sheet, &p), 53);
    int x = x_at(stacked);
    CHECK((info.style & 0x10000000) && info.outer.x == x && info.outer.y == Top &&
              info.inside.right == x + SheetWidth && info.inside.bottom == Top + SheetHeight &&
              p.show == 1 && p.normal.x == x && p.normal.y == Top &&
              p.normal.right == x + SheetWidth && p.normal.bottom == Top + SheetHeight,
          54);
}
static void arrange(U mode) {
    Place p;
    p.length = sizeof p;
    CHECK(GetWindowPlacement(sheet, &p), 55);
    if (p.show == 2 || p.show == 3)
        ShowWindow(sheet, 4); // Also bring back parked notes without taking focus.
    p.show = 8;               // SW_SHOWNA. Changing the arrangement must not steal focus.
    p.flags = 0;
    p.normal.x = x_at(mode);
    p.normal.right = p.normal.x + SheetWidth;
    CHECK(SetWindowPlacement(sheet, &p), 56);
    stacked = mode;
    check_layout();
    refresh();
}
static void regroup(void) {
    U next = !stacked;
    H peer[Sheets];
    for (U i = 0; i < Sheets; i++) {
        peer[i] = FindWindowW(class_name, topics[i]);
        if (!peer[i]) {
            status = L"起動待ち";
            refresh();
            return;
        }
    }
    for (U i = 0; i < Sheets; i++)
        if (i != index)
            CHECK(PostMessageW(peer[i], Arrange, next, 0), 57);
    arrange(next);
}
static void mark_changed(void) {
    status = L"未保存";
    refresh();
}
static void command(int x) {
    if (x >= 16 && x < 77) {
        marked = !marked;
        mark_changed();
    } else if (x >= 85 && x < 154)
        regroup();
    else if (x >= 162 && x < 220)
        save_note();
}
static Word root(H h, U msg, Word w, Word l) {
    if (msg == 20)
        return 1;
    if (msg == 15) {
        paint(h);
        return 0;
    }
    if (msg == 16) {
        CHECK(SetEvent(closing), 58);
        live = 0;
        CHECK(DestroyWindow(h), 59);
        return 0;
    }
    if (msg == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (live && msg == Arrange && w <= 1 && !l) {
        arrange(w);
        return 0;
    }
    if (live && msg == 6) {
        Word result = DefWindowProcW(h, msg, w, l);
        active = !!(W)w;
        if (active)
            SetFocus(fields[row]);
        refresh();
        return result;
    }
    if (live && msg == 0x201 && (short)l >= DetailLeft) {
        Info info;
        info.length = sizeof info;
        CHECK(GetWindowInfo(h, &info), 71);
        int x = (short)l, y = (short)(l >> 16);
        if (expanded(&info) && x < info.inside.right - info.inside.x - 40 && y >= 73 &&
            y < 73 + Rows * 42 && (y - 73) % 42 < 32)
            SetFocus(fields[(y - 73) / 42]);
        return 0;
    }
    if (live && msg == 0x201 && (short)(l >> 16) >= 247 && (short)(l >> 16) < 279) {
        command((short)l);
        return 0;
    }
    if (live && msg == 0x111) {
        U i = (W)w - EditBase;
        if (i < Rows && (H)l == fields[i]) {
            if ((w >> 16) == 0x300)
                mark_changed();
            if ((w >> 16) == 0x100) {
                row = i;
                refresh();
            }
            return 0;
        }
    }
    return DefWindowProcW(h, msg, w, l);
}
static void create_note(void) {
    static Class c;
    c.instance = GetModuleHandleW(0);
    c.proc = root;
    c.name = class_name;
    CHECK(RegisterClassW(&c), 60);
    sheet = CreateWindowExW(0, c.name, topics[index], 0x80000000, x_at(0), Top, SheetWidth,
                            SheetHeight, 0, 0, c.instance, 0);
    CHECK(sheet, 61);
    for (U i = 0; i < Rows; i++) {
        fields[i] = CreateWindowExW(0, L"EDIT", L"", 0x50010080, 18, 75 + 42 * i, 200, 28, sheet,
                                    (H)(Word)(EditBase + i), c.instance, 0);
        CHECK(fields[i], 62);
        SendMessageW(fields[i], SetMargins, 3, 0x70007);
        SendMessageW(fields[i], LimitText, Letters, 0);
    }
    load_note();
    live = 1;
    ShowWindow(sheet, 8);
    CHECK(UpdateWindow(sheet), 63);
    check_layout();
    if (!index) {
        CHECK(SetForegroundWindow(sheet), 64);
        SetFocus(fields[0]);
    }
}
static int shortcut(Word key) {
    if (key == 27)
        SendMessageW(sheet, 16, 0, 0);
    else if (key == 9 || key == 13 || key == 38 || key == 40) {
        U delta = key == 38 || (key == 9 && GetKeyState(16) < 0) ? Rows - 1 : 1;
        SetFocus(fields[(row + delta) % Rows]);
    } else if (GetKeyState(17) < 0 && (key == 'S' || key == 'N' || key == 'D')) {
        // Check the actual keyboard destination before changing a private file.
        CHECK(GetForegroundWindow() == sheet && GetFocus() == fields[row], 65);
        command(key == 'S' ? 180 : key == 'N' ? 100 : 30);
    } else
        return 0;
    return 1;
}
void start(void) {
    const W *command = GetCommandLineW();
    U n = length(command);
    CHECK(n > 2 && command[n - 2] == ' ', 66);
    index = command[n - 1] - '1';
    CHECK(index < Sheets, 67);
    closing = CreateEventW(0, 1, 0, L"机の付箋を閉じる");
    CHECK(closing, 68);
    create_note();
    while (live) {
        U which = MsgWaitForMultipleObjectsEx(1, &closing, 0xffffffffu, 0x4ff, 4);
        if (which == 0) {
            SendMessageW(sheet, 16, 0, 0);
            break;
        }
        CHECK(which == 1, 69);
        Message m;
        while (live && PeekMessageW(&m, 0, 0, 0, 1)) {
            if (m.msg == 18) {
                live = 0;
                break;
            }
            if (m.msg != 256 || !shortcut(m.wp)) {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
        }
    }
    CHECK(CloseHandle(closing), 70);
    ExitProcess(0);
}
