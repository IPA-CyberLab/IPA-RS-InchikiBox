// The very same program saves a 24-bit BMP on the reference desktop,
// exchanges it with another process and reopens it through CreateFileW.
#include "api.h"
#include "bitmap.h"
#include "paint.h"
static int dragging, prior;
static void redraw(void) {
    CHECK(InvalidateRect(window, 0, 0) && UpdateWindow(window), 40);
}
static void remember(void) {
    CHECK(GdiFlush(), 41);
    for (U i = 0; i < Pixels; i++)
        before[i] = page.color[i];
    can_undo = 1;
}
static void action(int x) {
    if (x >= 20 && x < 96 && can_undo) {
        CHECK(GdiFlush(), 42);
        for (U i = 0; i < Pixels; i++)
            page.color[i] = before[i];
        can_undo = 0;
        status = L"戻しました";
    } else if (x >= 108 && x < 184) {
        status = store() ? L"保存しました" : L"保存失敗";
    } else if (x >= 196 && x < 276) {
        status = send_file() ? L"送信しました" : L"送信失敗";
    } else if (x >= 304 && x < 448 && available) {
        remember();
        for (U i = 0; i < Pixels; i++)
            page.color[i] = mail.color[i];
        status = L"取込完了";
    } else
        return;
    redraw();
}
static void point_input(int x, int y, int first) {
    if (x < Left || x >= Left + Columns * Cell || y < Top || y >= Top + Rows * Cell) {
        if (first && y >= 266 && y < 290 && x >= Left && x < Left + 32 * Colors) {
            selected = (x - Left) / 32;
            status = selected ? L"色を変更" : L"消しゴム";
            redraw();
        } else if (first && y >= 300 && y < 330)
            action(x);
        return;
    }
    int at = (y - Top) / Cell * Columns + (x - Left) / Cell;
    if (first) {
        remember();
        dragging = 1;
        prior = -1;
        SetCapture(window);
        CHECK(GetCapture() == window, 43);
    }
    if (at == prior)
        return;
    prior = at;
    CHECK(GdiFlush(), 44);
    page.color[at] = palette[selected];
    status = L"編集中";
    redraw();
}
static Word root(H h, U m, Word w, Word l) {
    if (m == 0x4a && live)
        return receive_file((H)w, (const SharedFile *)l);
    if (m == 20)
        return 1;
    if (m == 15) {
        paint(h);
        return 0;
    }
    if (live) {
        if (m == 0x201 || (m == 0x200 && dragging && GetCapture() == h)) {
            point_input((short)l, (short)(l >> 16), m == 0x201);
            return 0;
        }
        if (m == 0x202 && dragging) {
            dragging = 0;
            if (GetCapture() == window)
                CHECK(ReleaseCapture(), 45);
            return 0;
        }
        if (m == 0x215)
            dragging = 0;
        if (m == 256 && GetKeyState(17) < 0) {
            if (w == 'S')
                action(120);
            if (w == 'Z')
                action(40);
        }
        if (m == 256 && w == 27) {
            H peer = FindWindowW(RECEIVER, 0);
            if (peer)
                CHECK(PostMessageW(peer, 16, 0, 0), 46);
            m = 16;
        }
    }
    if (m == 16) {
        live = 0;
        CHECK(DestroyWindow(h), 47);
        return 0;
    }
    if (m == 2) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
#include "check.h"
void start(void) {
    const W *cmd = GetCommandLineW();
    int reopen = ends(cmd, L"--reopen");
    compact = reopen || ends(cmd, L"--check");
    open_sheet(&page);
    open_sheet(&mail);
    start_image();
    int loaded = restore();
    status = loaded < 0 ? L"読込失敗" : loaded ? L"読込完了" : L"新規";
    static Class c;
    c.name = DESK;
    c.proc = root;
    c.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&c), 1);
    window =
        CreateWindowExW(0, DESK, DESK, 0x80000000, compact ? -150 : Origin, compact ? -100 : 20,
                        compact ? 128 : 464, compact ? 90 : 344, 0, 0, c.instance, 0);
    CHECK(window, 2);
    live = 1;
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 3);
    if (compact)
        check_stamp(reopen, loaded);
#ifndef _M_ARM64
    else
        CHECK(SetForegroundWindow(window), 4);
#endif
    Message m;
    int ok;
    while ((ok = GetMessageW(&m, 0, 0, 0)) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    close_sheet(&page);
    close_sheet(&mail);
    ExitProcess(ok == 0 ? 0 : 5);
}
