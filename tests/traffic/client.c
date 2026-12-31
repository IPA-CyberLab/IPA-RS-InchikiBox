// Two self-contained PE processes, one for each guest ISA, on one desktop.
#include "channel.h"
enum {
    White = 0xffffff,
    Ink = 0x112842,
    Slate = 0x435b73,
    Line = 0xd9e4ed,
    Fog = 0xf3f7fb,
    Mint = 0x5be1be,
    Warning = 0x9c3f24
};
static void decimal(H dc, int end, int y, Q value, U color) {
    W buf[21] = {0};
    int n = 20;
    do {
        buf[--n] = '0' + value % 10;
        value /= 10;
    } while (value);
    text(dc, end - 8 * (20 - n), y, buf + n, color);
}
static void total(H dc, int x, const W *name, Q bytes, U packets) {
    block(dc, x, 56, 210, 48, Fog);
    block(dc, x, 56, 3, 48, Tint);
    text(dc, x + 13, 64, name, Slate);
    decimal(dc, x + 171, 64, bytes, Ink);
    text(dc, x + 181, 64, L"B", Slate);
    decimal(dc, x + 171, 82, packets, Slate);
    text(dc, x + 181, 82, L"件", Slate);
}
static void paint(H dc) {
    CHECK(SetBkMode(dc, 1), 30);
    block(dc, 0, 0, 464, 344, White);
    block(dc, 0, 0, 464, 44, Ink);
    for (int i = 0; i < 4; ++i)
        block(dc, 20 + 6 * i, 25 - 4 * i, 4, 5 + 4 * i, Mint);
    text(dc, 55, 14, L"通信モニター", White);
    block(dc, 166, 10, 62, 24, Tint);
    text(dc, 197 - 4 * length(ARCH), 14, ARCH, White);
    text(dc, 323, 14, L"通信相手", 0xc2d5e6);
    text(dc, 399, 14, PEER, Mint);
    total(dc, 16, L"送信", sentBytes, sentCount);
    total(dc, 238, L"受信", receivedBytes, receivedCount);
    for (int i = 0; i < 2; ++i) {
        int x = 16 + i * 55;
        int chosen = protocol == (U)i;
        block(dc, x, 116, 55, 32, chosen ? Tint : Fog);
        text(dc, x + 11, 124, i ? L"IPv6" : L"IPv4", chosen ? White : Slate);
    }
    text(dc, 141, 124, L"送る", Ink);
    static const W *const caption[] = {L"24 B", L"256 B", L"1 KiB"};
    for (int i = 0; i < 3; ++i) {
        int x = 184 + 90 * i;
        int marked = sentCount && sizeChoice == (U)i;
        block(dc, x, 116, 84, 32, marked ? Tint : Pale);
        text(dc, x + 42 - 4 * length(caption[i]), 124, caption[i], marked ? White : Tint);
    }
    text(dc, 16, 164, L"直近の通信", Ink);
    text(dc, 132, 164, L"連番", Slate);
    text(dc, 214, 164, L"経路", Slate);
    text(dc, 380, 164, L"サイズ", Slate);
    block(dc, 16, 186, 432, 1, Line);
    if (!count) {
        text(dc, 24, 211, L"サイズを選ぶと相手に届きます", Slate);
        text(dc, 24, 236, L"キー  4 / 6  経路     1 / 2 / 3  送信", Tint);
    }
    for (U i = 0; i < count; ++i) {
        Transfer r = history[i];
        int y = 193 + i * 29;
        if (!i)
            block(dc, 16, y - 4, 432, 25, Fog);
        text(dc, 25, y, r.writing ? L"送信" : L"受信", r.writing ? Tint : Ink);
        decimal(dc, 164, y, r.sequence, Slate);
        text(dc, 214, y, r.ipv6 ? L"IPv6" : L"IPv4", Slate);
        block(dc, 277, y + 6, 80, 5, Line);
        block(dc, 277, y + 6, 3 + 77 * r.bytes / 1024, 5, Tint);
        decimal(dc, 424, y, r.bytes, Ink);
        text(dc, 431, y, L"B", Slate);
    }
    block(dc, 0, 282, 464, 62, Fog);
    block(dc, 0, 282, 464, 1, Line);
    text(dc, 16, 293, L"仮想機器", Slate);
    text(dc, 16, 314, device, Ink);
    text(dc, 177, 293, L"全体の送信量", Slate);
    decimal(dc, 254, 314, adapter.out, Ink);
    text(dc, 263, 314, L"B", Slate);
    text(dc, 369, 293, L"破棄", Slate);
    decimal(dc, 397, 314, adapter.drops, adapter.drops ? Warning : Ink);
    text(dc, 407, 314, L"件", Slate);
}
static int target(Word point) {
    int x = (short)point, y = (short)(point >> 16);
    if (contains(x, y, 16, 116, 110, 32))
        return x < 71 ? 4 : 6;
    for (int i = 0; i < 3; ++i)
        if (contains(x, y, 184 + 90 * i, 116, 84, 32))
            return i + 1;
    return 0;
}
static void select_action(int id) {
    if (id >= 1 && id <= 3)
        transmit(id - 1);
    if (id == 4 || id == 6) {
        protocol = id == 6;
        refresh();
    }
}
static Word message(H hwnd, U id, Word wp, Word lp) {
    if (id == 15) {
        Paint p;
        H dc = BeginPaint(hwnd, &p);
        CHECK(dc, 31);
        paint(dc);
        CHECK(EndPaint(hwnd, &p), 32);
        return 0;
    }
    if (id == 20)
        return 1;
    if (id == Quit || (id == 0x100 && wp == 27)) {
        CHECK(SetEvent(signals[0]), 33);
        return 0;
    }
    if (ready && id == 0x100 && wp >= '1' && wp <= '6') {
        select_action(wp - '0');
        return 0;
    }
    if (ready && id == 0x201) {
        pressed = target(lp);
        if (pressed)
            SetCapture(hwnd);
        return 0;
    }
    if (id == 0x202 && pressed) {
        int chosen = pressed;
        pressed = 0;
        CHECK(ReleaseCapture(), 34);
        if (chosen == target(lp))
            select_action(chosen);
        return 0;
    }
    if (id == 0x215)
        pressed = 0;
    return DefWindowProcW(hwnd, id, wp, lp);
}
void start(void) {
    static Class c;
    connect_pair();
    c.instance = instance = GetModuleHandleW(0);
    c.proc = message;
    c.name = CAPTION;
    CHECK(RegisterClassW(&c), 35);
    window = CreateWindowExW(0, CAPTION, CAPTION, 0x80000000u, Origin, 20, 464, 344, 0, 0,
                             instance, 0);
    CHECK(window, 36);
    ShowWindow(window, 8);
    ready = 1;
    CHECK(UpdateWindow(window), 37);
    for (;;) {
        U index = MsgWaitForMultipleObjectsEx(3, signals, ~0u, 0x4ff, 4);
        if (!index)
            break;
        if (index == 1 || index == 2)
            receive(index - 1);
        else if (index == 3) {
            Message m;
            if (PeekMessageW(&m, 0, 0, 0, 1)) {
                if (m.msg == 18)
                    CHECK(SetEvent(signals[0]), 38);
                else {
                    TranslateMessage(&m);
                    DispatchMessageW(&m);
                }
            }
        } else
            ExitProcess(39);
    }
    ready = 0;
    CHECK(DestroyWindow(window), 40);
    close_pair();
    ExitProcess(0);
}
