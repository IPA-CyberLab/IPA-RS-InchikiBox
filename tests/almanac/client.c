// Two freestanding Win64 processes share the number of selected days.
// Each owns a standard overlapped window. The caption belongs to USER.
#include "../form/api.h"
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API int InvalidateRect(H, const Rect *, int);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API int GetWindowRect(H, Rect *);
API H GetCapture(void);
enum { Dates = 31, Report = 0x8001, Margin = 14, First = 70, Footer = 33 };
static H page, closing;
static U second, live, marked, own, other, in_drag, drag_kind;
static const W *const months[] = {L"２０２６年 １２月", L"２０２７年 １月"};
static const W *const names[] = {L"冬の予定表・１２月", L"冬の予定表・１月"};
static const W *const changed[] = {L"冬の予定表・１２月  選択中", L"冬の予定表・１月  選択中"};
static const W *const days[] = {L"日", L"月", L"火", L"水", L"木", L"金", L"土"};
static U length(const W *s) {
    U n = 0;
    while (s[n])
        n++;
    return n;
}
static U color(U rgb) {
    return (rgb >> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
}
static void fill(H dc, Rect r, U rgb) {
    H brush = CreateSolidBrush(color(rgb));
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 41);
}
static void text(H dc, int x, int y, const W *s, U rgb) {
    CHECK(SetTextColor(dc, color(rgb)) != ~0u && TextOutW(dc, x, y, s, length(s)), 42);
}
static void digits(H dc, int x, int y, U n, U rgb) {
    W s[3] = {L'0' + n / 10, L'0' + n % 10, 0};
    text(dc, x, y, s + (n < 10), rgb);
}
static Rect client(H h) {
    Rect r;
    CHECK(GetClientRect(h, &r), 43);
    return r;
}
static Rect cell(Rect r, int index) {
    int col = index % 7, row = index / 7;
    int w = r.right - 2 * Margin, height = r.bottom - First - Footer;
    return (Rect){Margin + col * w / 7, First + row * height / 6, Margin + (col + 1) * w / 7 - 2,
                  First + (row + 1) * height / 6 - 2};
}
static int offset(void) {
    return second ? 5 : 2;
}
static void paint(H h) {
    Paint paint;
    H dc = BeginPaint(h, &paint);
    CHECK(dc && SetBkMode(dc, 1), 44);
    Rect r = client(h);
    U ink = second ? 0x613e5e : 0x16463d;
    U tint = second ? 0xf2e7f3 : 0xdff2ed;
    U accent = second ? 0xa64968 : 0x107567;
    fill(dc, r, 0xfffefa);
    if (r.right >= 286 && r.bottom >= 245) {
        fill(dc, (Rect){0, 0, r.right, 38}, tint);
        text(dc, Margin, 11, months[second], ink);
        text(dc, r.right - Margin - 112, 11,
             !in_drag             ? L"日付を選択"
             : drag_kind == 0x214 ? L"大きさを変更"
                                  : L"移動中",
             ink);
        for (int i = 0; i < 42; i++) {
            Rect c = cell(r, i);
            int col = i % 7, d = i - offset() + 1;
            int x = (c.x + c.right) / 2;
            U label = col == 0 ? 0xad3737 : col == 6 ? 0x295aa6 : ink;
            if (i < 7)
                text(dc, x - 8, 46, days[i], label);
            if (d < 1 || d > Dates)
                continue;
            int on = (marked >> (d - 1)) & 1;
            fill(dc, c, on ? accent : col == 0 || col == 6 ? tint : 0xf2f3ef);
            digits(dc, x - (d < 10 ? 4 : 8), (c.y + c.bottom) / 2 - 8, d, on ? 0xffffff : label);
        }
        int y = r.bottom - 25;
        text(dc, Margin, y, L"今月", ink);
        digits(dc, Margin + 43, y, own, accent);
        text(dc, Margin + 64, y, L"日", ink);
        text(dc, r.right - 154, y, L"２か月の合計", ink);
        digits(dc, r.right - 51, y, own + other, accent);
        text(dc, r.right - 30, y, L"日", ink);
    }
    CHECK(EndPaint(h, &paint), 45);
}
static void refresh(H h) {
    CHECK(InvalidateRect(h, 0, 0) && UpdateWindow(h), 46);
}
static void pick(int x, int y) {
    Rect r = client(page);
    for (int d = 0; d < Dates; d++) {
        Rect c = cell(r, d + offset());
        if (x < c.x || x >= c.right || y < c.y || y >= c.bottom)
            continue;
        U mask = 1u << d;
        marked ^= mask;
        if (marked & mask)
            own++;
        else
            own--;
        CHECK(SetWindowTextW(page, own ? changed[second] : names[second]), 47);
        H peer = FindWindowW(names[!second], 0);
        CHECK(peer && PostMessageW(peer, Report, own, 0), 48);
        refresh(page);
        break;
    }
}
static Word root(H h, U msg, Word w, Word l) {
    if (msg == 0x24) {
        // MINMAXINFO.ptMinTrackSize, measured in outer window pixels.
        int *limits = (int *)l;
        limits[6] = 316;
        limits[7] = 292;
        return 0;
    }
    if (msg == 15) {
        paint(h);
        return 0;
    }
    if (msg == 16) {
        CHECK(SetEvent(closing), 49);
        live = 0;
        CHECK(DestroyWindow(h), 50);
        return 0;
    }
    if (msg == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (live && msg == 5 && w != 1) {
        Rect r = client(h);
        CHECK(r.right == (W)l && r.bottom == (W)(l >> 16), 51);
        refresh(h);
        return 0;
    }
    if (live && msg == 0x231) {
        CHECK(!in_drag && GetCapture() == h, 52);
        in_drag = 1;
        drag_kind = 0;
        return 0;
    }
    if (live && (msg == 0x216 || msg == 0x214)) {
        CHECK(in_drag && GetCapture() == h, 53);
        Rect *r = (Rect *)l;
        if (msg == 0x216) {
            CHECK(!w, 54);
            // Keep a title reachable when the pointer crosses the top.
            if (r->y < 0) {
                r->bottom -= r->y;
                r->y = 0;
            }
        } else {
            CHECK(w >= 1 && w <= 8 && r->right - r->x >= 316 && r->bottom - r->y >= 292, 55);
        }
        drag_kind = msg;
        return 1;
    }
    if (live && msg == 0x232) {
        CHECK(in_drag, 56);
        in_drag = drag_kind = 0;
        refresh(h);
        return 0;
    }
    if (live && msg == 0x201) {
        pick((short)l, (short)(l >> 16));
        return 0;
    }
    if (live && msg == Report) {
        CHECK(w <= Dates && !l, 57);
        other = w;
        refresh(h);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
void start(void) {
    const W *args = GetCommandLineW();
    U n = length(args);
    CHECK(n > 2 && args[n - 2] == ' ', 58);
    second = args[n - 1] - '1';
    CHECK(second < 2, 59);
    closing = CreateEventW(0, 1, 0, L"冬の予定表を閉じる");
    CHECK(closing, 60);
    static Class c;
    c.instance = GetModuleHandleW(0);
    c.proc = root;
    c.name = names[second];
    CHECK(RegisterClassW(&c), 61);
    page = CreateWindowExW(0, c.name, c.name, 0x00cf0000, 24 + 504 * second, 19, 472, 346, 0, 0,
                           c.instance, 0);
    CHECK(page, 62);
    Rect outside, inside = client(page);
    CHECK(GetWindowRect(page, &outside) && outside.x == 24 + 504 * (int)second && outside.y == 19 &&
              outside.right - outside.x == 472 && outside.bottom - outside.y == 346 &&
              inside.right == 456 && inside.bottom == 307,
          63);
    live = 1;
    ShowWindow(page, 8);
    CHECK(UpdateWindow(page), 64);
    if (!second)
        CHECK(SetForegroundWindow(page), 65);
    while (live) {
        U which = MsgWaitForMultipleObjectsEx(1, &closing, 0xffffffffu, 0x4ff, 4);
        if (!which) {
            SendMessageW(page, 16, 0, 0);
            break;
        }
        CHECK(which == 1, 66);
        Message m;
        while (live && PeekMessageW(&m, 0, 0, 0, 1)) {
            if (m.msg == 18) {
                live = 0;
                break;
            }
            if (m.msg == 256 && m.wp == 27)
                SendMessageW(page, 16, 0, 0);
            else {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
        }
    }
    CHECK(CloseHandle(closing), 67);
    ExitProcess(0);
}
