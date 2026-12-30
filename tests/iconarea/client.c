// Two independent Windows processes register the same numeric ID.
// One requests the version-4 callback and Unicode tip, the other uses
// the original callback and a CP932 tip. Neither shares guest pointers.
#include "api.h"
enum { Add, Modify, Delete, SetFocusOp, SetVersion, ID = 0x4312, Callback = 0x8021 };
// NIF_INFO uses the same-size structures and the caller's own code page.
// Both notifications are silent. Neither relies on an Explorer resource.
static ItemW wide = {.title = L"受信箱",
                     .info = L"新しいお知らせがあります。\r\n押すと確認回数に加わります。",
                     .flags = 0x11};
static ItemA narrow = {.title = {0x8d, 0xec, 0x8b, 0xc6, 0x83, 0x81, 0x83, 0x82},
                       // 作業メモ / 通知を押すと確認回数が増えます。
                       .info = {0x92, 0xca, 0x92, 0x6d, 0x82, 0xf0, 0x89, 0x9f, 0x82, 0xb7, 0x82,
                                0xc6, 0x8a, 0x6d, 0x94, 0x46, 0x89, 0xf1, 0x90, 0x94, 0x82, 0xaa,
                                0x91, 0x9d, 0x82, 0xa6, 0x82, 0xdc, 0x82, 0xb7, 0x81, 0x42},
                       .flags = 0x11};
static U pending, showing;
static Header *header;
static Identity key;
static H window, ending, module;
static U second, live, count, last, phase, hidden, present;
static U length(const W *s) {
    U n = 0;
    while (s[n])
        n++;
    return n;
}
#include "draw.h"
static int request(U command, U fields) {
    header->fields = fields;
    return second ? Shell_NotifyIconA(command, &narrow) : Shell_NotifyIconW(command, &wide);
}
static H picture(void) {
    static U pixels[256];
    static const B mask[32] = {0};
    U fill = count ? 0xe69436 : second ? 0xb79af5 : 0x53d6bb;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            U mark = 0;
            if (second && x >= 2 && x < 14 && y >= 1 && y < 15)
                mark = y > 2 && y < 13 && !(y % 3) && x > 3 && x < 12 ? Ink : fill;
            if (!second && x >= 1 && x < 15 && y >= 3 && y < 14)
                mark = x == y - 2 || x == 17 - y ? Ink : fill;
            pixels[y * 16 + x] = mark ? 0xff000000 | mark : 0;
        }
    return CreateIcon(module, 16, 16, 1, 32, mask, (const B *)pixels);
}
static void set_image(int create) {
    header->icon = picture();
    CHECK(header->icon, 10);
    CHECK(request(create ? Add : Modify, create ? 1 | 2 | 4 | 128 : 2), 11);
    CHECK(DestroyIcon(header->icon), 12);
    // The shell has a snapshot. Failure must preserve that copy.
    CHECK(!request(Modify, 2) && GetLastError() == 1414, 13);
    if (create) {
        CHECK(!request(Add, 1) && GetLastError() == 183, 14);
        if (!second) {
            wide.version = 4;
            CHECK(request(SetVersion, 0), 15);
        }
        present = 1;
    }
}
static Rect position(void) {
    Rect r;
    CHECK(!Shell_NotifyIconGetRect(&key, &r) && r.x < r.right && r.y < r.bottom, 16);
    return r;
}
static void absent(void) {
    Rect r = {1, 2, 3, 4};
    CHECK(Shell_NotifyIconGetRect(&key, &r) < 0, 17);
    CHECK(r.x == 1 && r.y == 2 && r.right == 3 && r.bottom == 4, 18);
}
static void info(U cancel) {
    W w = wide.info[0];
    B b = narrow.info[0];
    if (cancel)
        wide.info[0] = narrow.info[0] = 0;
    CHECK(request(Modify, 16), 47);
    wide.info[0] = w;
    narrow.info[0] = b;
    pending = !cancel;
}
static void info_errors(void) {
    CHECK(!request(Modify, 64) && GetLastError() == 87, 48);
    wide.flags = narrow.flags = 0x14;
    CHECK(!request(Modify, 16) && GetLastError() == 50, 49);
    wide.flags = narrow.flags = 0x11;
    W w = wide.info[0];
    B b = narrow.info[1];
    wide.info[0] = 0xd800;
    narrow.info[1] = 0;
    CHECK(!request(Modify, 16) && GetLastError() == (second ? 1113u : 50u), 50);
    wide.info[0] = w;
    narrow.info[1] = b;
}
static void button(int x, int y) {
    if (x >= 198 && x < 318 && y >= 20 && y < 54 && present && !hidden) {
        info(pending);
        CHECK(InvalidateRect(window, 0, 0), 51);
        return;
    }
    if (y < 202 || y >= 246)
        return;
    if (x >= 20 && x < 230 && present) {
        hidden ^= 1;
        wide.stateMask = narrow.stateMask = 1;
        wide.state = narrow.state = hidden;
        CHECK(request(Modify, 8), 19);
        if (hidden) {
            pending = 0;
            absent();
        } else
            position();
    } else if (x >= 244 && x < 454) {
        if (present) {
            CHECK(request(Delete, 0), 20);
            CHECK(!request(Delete, 0) && GetLastError() == 1168, 21);
            pending = present = hidden = phase = 0;
            absent();
        } else {
            set_image(1);
            position();
        }
    } else
        return;
    CHECK(InvalidateRect(window, 0, 0), 22);
}
static void notify(Word wp, Word lp) {
    U event = lp & 0xffff;
    if (second)
        CHECK(wp == ID && lp == event, 26);
    else {
        CHECK((lp >> 16) == ID && !(wp >> 32), 27);
        if (event != 0x200 && (event < 0x402 || event > 0x405)) {
            int x = (short)wp, y = (short)(wp >> 16);
            Rect r = position();
            CHECK(r.x <= x && x < r.right && r.y <= y && y < r.bottom, 28);
        }
    }
    if (event >= 0x402 && event <= 0x405) {
        if (event == 0x402) {
            CHECK(!showing, 52);
            showing = 1;
        } else {
            CHECK(showing, 53);
            pending = showing = 0;
            if (event == 0x405) {
                count = (count + 1) % 100;
                last = 3;
                if (present)
                    set_image(0);
            } else
                last = event == 0x404 ? 4 : 5;
        }
        CHECK(InvalidateRect(window, 0, 0), 54);
        return;
    }
    CHECK(present && !hidden, 25);
    if (event == 0x200)
        return;
    int keyboard = !second && (event == 0x401 || (event == 0x7b && phase != 0x205));
    if (keyboard) {
        Rect r = position();
        CHECK((short)wp == r.x && (short)(wp >> 16) == r.y, 32);
        phase = event == 0x401 ? 0x202 : 0x205;
    }
    if (event == 0x201 || event == 0x204) {
        phase = event;
        return;
    }
    if (event == 0x202 || event == 0x205) {
        CHECK(phase == event - 1, 29);
        phase = event;
        if (!second)
            return;
    } else if (!keyboard)
        CHECK(!second && ((event == 0x400 && phase == 0x202) || (event == 0x7b && phase == 0x205)),
              30);
    last = phase == 0x202 ? 1 : 2;
    count = last == 1 ? (count + 1) % 100 : 0;
    phase = 0;
    set_image(0);
    if (keyboard) {
        CHECK(request(SetFocusOp, 0), 33);
        CHECK(!request(SetFocusOp, 0) && GetLastError() == 5, 34);
    }
    CHECK(InvalidateRect(window, 0, 0), 31);
}
static Word root(H h, U msg, Word wp, Word lp) {
    if (msg == 15) {
        draw(h);
        return 0;
    }
    if (msg == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (!live)
        return DefWindowProcW(h, msg, wp, lp);
    if (msg == 16 || (msg == 0x100 && wp == 27)) {
        CHECK(SetEvent(ending), 32);
        live = 0;
        CHECK(DestroyWindow(h), 33);
        return 0;
    }
    if (msg == Callback + second) {
        notify(wp, lp);
        return 0;
    }
    if (msg == 0x202) {
        button((short)lp, (short)(lp >> 16));
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void open_window(void) {
    static Class c;
    module = c.instance = GetModuleHandleW(0);
    c.name = L"通知パネル";
    c.proc = root;
    CHECK(RegisterClassW(&c), 34);
    window = CreateWindowExW(0, c.name, second ? L"メモ" : L"受信箱", 0x80000000, second ? 524 : 26,
                             26, 474, 270, 0, 0, module, 0);
    CHECK(window, 35);
    header = second ? &narrow.head : &wide.head;
    *header = (Header){second ? sizeof(ItemA) : sizeof(ItemW), window, ID, 0, Callback + second, 0};
    key = (Identity){sizeof(Identity), window, ID, {0}};
    static const B memo[] = {0x83, 0x81, 0x83, 0x82, 0};
    static const W inbox[] = L"受信箱";
    for (U i = 0; i < sizeof memo; i++)
        narrow.tip[i] = memo[i];
    for (U i = 0; i < sizeof inbox / sizeof *inbox; i++)
        wide.tip[i] = inbox[i];
    live = 1;
    ShowWindow(window, 8);
    CHECK(UpdateWindow(window), 36);
    if (!second)
        CHECK(SetForegroundWindow(window), 37);
    absent();
    set_image(1);
    position();
    info_errors();
    CHECK(InvalidateRect(window, 0, 0) && UpdateWindow(window), 46);
}
void start(void) {
    const W *cmd = GetCommandLineW();
    U n = length(cmd);
    CHECK(n >= 3 && cmd[n - 2] == ' ', 38);
    second = cmd[n - 1] - '1';
    CHECK(second < 2, 39);
    ending = CreateEventW(0, 1, 0, L"通知パネルの終了");
    H ready = CreateEventW(0, 1, 0, L"受信箱の登録");
    CHECK(ending && ready, 40);
    if (second)
        CHECK(!WaitForSingleObject(ready, 10000), 41);
    open_window();
    if (!second)
        CHECK(SetEvent(ready), 42);
    while (live) {
        U reason = MsgWaitForMultipleObjectsEx(1, &ending, ~0u, 0x4ff, 4);
        if (!reason) {
            live = 0;
            CHECK(DestroyWindow(window), 43);
            break;
        }
        CHECK(reason == 1, 44);
        Message msg;
        while (live && PeekMessageW(&msg, 0, 0, 0, 1))
            DispatchMessageW(&msg);
    }
    CHECK(CloseHandle(ready) && CloseHandle(ending), 45);
    ExitProcess(0);
}
