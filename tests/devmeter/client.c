// A private Win32 control panel. All displayed values come from the
// interpreted driver or the user's scoped volume, never a host device.
#include "../appdesk/api.h"
#undef CHECK
#include "../ifacekeys/properties.h"
#include "../ifacelive/custom.h"
enum {
    Width = 664,
    Height = 348,
    Left = 180,
    Top = 18,
    Down = 1,
    Up,
    Save,
    Load,
    Query,
    Ink = 0x132e47,
    Tint = 0xeff5f8,
    Gray = 0x47637a,
    Blue = 0x195ea1,
    Green = 0x087159,
    Pale = 0xd8eee9,
    White = 0xffffff,
    Warn = 0x9b330d
};
static H set, device;
static Entry face = {.size = sizeof face};
static struct {
    U cb;
    W path[128];
} details = {.cb = 8};
static W title[64];
static U sample, saved;
static const W *notice;
static int warning;
static const W state_name[] = L"装置の値.dat", temp_name[] = L"装置の値.tmp";
static U read_sample(void) {
    U a = 0, b = 0, kind, n;
    CHECK(SetupDiGetDeviceInterfacePropertyW(set, &face, &number_key, &kind, (B *)&a, 4, &n, 0) &&
              n == 4 && kind == 7 && a >= 1 && a <= 99,
          20);
    n = 4;
    CHECK(!CM_Get_Device_Interface_PropertyW(details.path, &number_key, &kind, (B *)&b, &n, 0) &&
              n == 4 && kind == 7 && a == b,
          21);
    return a;
}
static void write_sample(U value) {
    U n, seen = 0;
    CHECK(WriteFile(device, &value, 4, &n, 0) && n == 4, 22);
    CHECK(ReadFile(device, &seen, 4, &n, 0) && n == 4 && seen == value, 23);
    sample = read_sample();
    CHECK(sample == value, 24);
}
// A complete file is eight bytes with a separately checked type and value.
static U read_disk(void) {
    H h = CreateFileW(state_name, 0x80000000u, 1, 0, 3, 128, 0);
    if (h == (H)-1)
        return GetLastError() == 2 ? 0 : ~0u;
    Word size;
    U data[2], n;
    int ok = GetFileSizeEx(h, &size) && size == sizeof data &&
             ReadFile(h, data, sizeof data, &n, 0) && n == sizeof data && data[0] == 0x314d4249 &&
             data[1] >= 1 && data[1] <= 99;
    CHECK(CloseHandle(h), 25);
    return ok ? data[1] : ~0u;
}
static int save_disk(void) {
    H h = CreateFileW(temp_name, 0x40000000u, 0, 0, 2, 128, 0);
    if (h == (H)-1)
        return 0;
    U data[2] = {0x314d4249, sample}, n;
    int ok = WriteFile(h, data, sizeof data, &n, 0) && n == sizeof data && FlushFileBuffers(h);
    CHECK(CloseHandle(h), 26);
    if (!ok || !MoveFileExW(temp_name, state_name, 1))
        return 0;
    saved = read_disk();
    return saved == sample;
}
static void action(int which) {
    warning = 0;
    if (which == Down || which == Up) {
        if ((which == Down && sample == 1) || (which == Up && sample == 99)) {
            notice = L"設定できる範囲は 1 から 99 です";
            warning = 1;
        } else {
            write_sample(which == Up ? sample + 1 : sample - 1);
            notice = L"装置に書き込み、値を照合しました";
        }
    } else if (which == Save) {
        sample = read_sample();
        warning = !save_disk();
        notice = warning ? L"保存を確認できません" : L"このセッションに保存しました";
    } else if (which == Load) {
        saved = read_disk();
        if (saved && saved <= 99) {
            write_sample(saved);
            notice = L"保存した値を装置に戻しました";
        } else {
            notice = saved ? L"保存した値を読み取れません" : L"まだ保存されていません";
            warning = 1;
        }
    } else {
        sample = read_sample();
        notice = L"装置の値を再確認しました";
    }
    refresh();
}
static void numeral(H dc, int x, int y, U v, U color) {
    static const B segments[10] = {0x3f, 6, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 7, 0x7f, 0x6f};
    static const B bars[7][4] = {{4, 0, 20, 4},  {24, 4, 4, 18}, {24, 26, 4, 18}, {4, 44, 20, 4},
                                 {0, 26, 4, 18}, {0, 4, 4, 18},  {4, 22, 20, 4}};
    for (U i = 0; i < 7; i++)
        if (segments[v] & (1u << i))
            block(dc, x + bars[i][0], y + bars[i][1], bars[i][2], bars[i][3], color);
}
static const struct {
    int x, width, offset;
    const W *label;
} buttons[] = {{20, 88, 14, L"減らす -"},
               {116, 88, 14, L"増やす +"},
               {216, 112, 22, L"保存  F2"},
               {336, 136, 24, L"戻す  F3"},
               {480, 148, 24, L"再確認  F5"}};
static int button(int x, int y) {
    for (U i = 0; i < COUNT(buttons); i++)
        if (contains(x, y, buttons[i].x, 224, buttons[i].width, 38))
            return 1 + i;
    return 0;
}
static void paint(H dc) {
    Rect r = area();
    block(dc, 0, 0, r.right, r.bottom, White);
    block(dc, 0, 0, r.right, 60, Ink);
    for (int i = 0; i < 3; i++)
        block(dc, 22 + 8 * i, 34 - 7 * i, 5, 8 + 7 * i, i == 2 ? 0x79dac5 : 0xc2ebe8);
    text(dc, 62, 22, title, White);
    text(dc, 424, 22, L"操作側   " ARCH, 0xc8e1f3);
    block(dc, 20, 76, 390, 132, Tint);
    block(dc, 426, 76, 202, 132, Tint);
    text(dc, 42, 93, L"現在の値", Gray);
    if (sample >= 10)
        numeral(dc, 44, 126, sample / 10, Ink);
    numeral(dc, 81, 126, sample % 10, Ink);
    text(dc, 134, 127, L"設定範囲    1  -  99", Gray);
    block(dc, 134, 157, 250, 12, 0xd2e2eb);
    block(dc, 134, 157, (sample * 250 + 49) / 99, 12, Green);
    text(dc, 446, 93, L"保存した値", Gray);
    if (saved && saved <= 99) {
        if (saved >= 10)
            numeral(dc, 446, 126, saved / 10, Blue);
        numeral(dc, 483, 126, saved % 10, Blue);
    } else {
        text(dc, 446, 143, saved ? L"読込エラー" : L"未保存", saved ? Warn : Gray);
    }
    for (U i = 0; i < COUNT(buttons); i++) {
        int active = pressed == (int)i + 1;
        U fill = i == Save - 1 ? Blue : i < 2 ? Pale : Tint;
        block(dc, buttons[i].x, 224, buttons[i].width, 38, active ? Ink : fill);
        text(dc, buttons[i].x + buttons[i].offset, 235, buttons[i].label,
             active || i == Save - 1 ? White
             : i < 2                 ? Green
                                     : Ink);
    }
    text(dc, 21, 278, notice, warning ? Warn : Green);
    text(dc, 502, 278, L"終了   Esc", Gray);
}
static Word procedure(H h, U event, Word w, Word l) {
    if (event == 16 || (event == 256 && w == 27)) {
        closing = 1;
        return 0;
    }
    if (!ready)
        return DefWindowProcW(h, event, w, l);
    if (event == 15) {
        Paint p;
        H dc = BeginPaint(h, &p);
        CHECK(dc && SetBkMode(dc, 1), 27);
        paint(dc);
        CHECK(EndPaint(h, &p), 28);
        return 0;
    }
    if (event == 256) {
        if (w == 0x25 || w == 0xbd || w == 0x6d)
            action(Down);
        else if (w == 0x27 || w == 0xbb || w == 0x6b)
            action(Up);
        else if (w == 0x71)
            action(Save);
        else if (w == 0x72)
            action(Load);
        else if (w == 0x74 || w == 13)
            action(Query);
        else
            return DefWindowProcW(h, event, w, l);
        return 0;
    }
    if (event == 0x201 || event == 0x202) {
        int hit = button((short)l, (short)(l >> 16));
        if (event == 0x201 && hit) {
            pressed = hit;
            SetCapture(h);
            refresh();
        } else if (event == 0x202 && pressed) {
            int was = pressed;
            pressed = 0;
            ReleaseCapture();
            if (was == hit)
                action(hit);
            else
                refresh();
        }
        return 0;
    }
    return DefWindowProcW(h, event, w, l);
}
void start(void) {
    set = SetupDiGetClassDevsW(class_id, 0, 0, 18);
    CHECK(set && set != (H)-1 && SetupDiEnumDeviceInterfaces(set, 0, class_id, 0, &face) &&
              same_guid(face.id, class_id),
          11);
    U n, kind;
    CHECK(SetupDiGetDeviceInterfaceDetailW(set, &face, &details, sizeof details, &n, 0), 12);
    n = sizeof title;
    CHECK(!CM_Get_Device_Interface_PropertyW(details.path, &title_key, &kind, (B *)title, &n, 0) &&
              kind == 18 && n == sizeof title_text && !title[n / 2 - 1],
          13);
    B on = 0;
    CHECK(SetupDiGetDeviceInterfacePropertyW(set, &face, &enabled, &kind, &on, 1, &n, 0) &&
              n == 1 && kind == 17 && on == 255,
          14);
    device = CreateFileW(details.path, 0xc0000000u, 0, 0, 3, 0, 0);
    CHECK(device && device != (H)-1, 15);
    sample = read_sample();
    saved = read_disk();
    notice = L"仮想デバイスに接続しました";
    static Class c;
    c.instance = instance = GetModuleHandleW(0);
    c.name = L"Inchiki.DeviceMeter";
    c.proc = procedure;
    CHECK(RegisterClassW(&c), 16);
    window = CreateWindowExW(0, c.name, L"仮想デバイスの操作", 0x00cf0000, Left, Top, Width, Height,
                             0, 0, instance, 0);
    CHECK(window, 17);
    ready = 1;
    ShowWindow(window, 5);
    refresh();
    while (!closing) {
        Message m;
        int rc = GetMessageW(&m, 0, 0, 0);
        CHECK(rc >= 0, 18);
        if (!rc)
            break;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ready = 0;
    CHECK(DestroyWindow(window) && CloseHandle(device) && SetupDiDestroyDeviceInfoList(set), 19);
    ExitProcess(0);
}
