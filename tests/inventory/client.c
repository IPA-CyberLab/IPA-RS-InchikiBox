#include "bus.h"
enum {
    Left = 104,
    Top = 18,
    Width = 816,
    Height = 348,
    Ink = 0x193452,
    Muted = 0x486883,
    Accent = 0x1560bd,
    Deep = 0x0f3975,
    Teal = 0x057562,
    Rose = 0xa63524,
    SoftRose = 0xffebe7,
    White = 0xffffff,
    Side = 0xf0f5fb,
    Sky = 0xd9e9fb,
    Edge = 0xd7e2ee,
    Light = 0xe4f4f0,
    Root = 1,
    Child,
    Lower,
    Higher,
    SaveId,
    Reload,
    RemoveId
};
typedef struct {
    int x, y, width, height;
} Target;
static const Target hitboxes[] = {
    [Root] = {14, 70, 222, 40},      [Child] = {14, 112, 222, 40},   [Lower] = {456, 139, 42, 38},
    [Higher] = {506, 139, 42, 38},   [SaveId] = {275, 207, 144, 39}, [Reload] = {429, 207, 144, 39},
    [RemoveId] = {583, 207, 180, 39}};
static int hit(int x, int y) {
    for (unsigned i = Root; i < COUNT(hitboxes); i++) {
        const Target *t = &hitboxes[i];
        if (selected == tree.value && i > Child)
            break;
        if (contains(x, y, t->x, t->y, t->width, t->height))
            return (int)i;
    }
    return 0;
}
static void action(int which) {
    warning = 0;
    if (which == Root || which == Child)
        select_item(which == Child);
    else if (selected == tree.value) {
        message = L"管理番号は装置を選んでから入力してください";
        warning = 1;
    } else if (which == Reload) {
        close_inventory();
        open_inventory();
        reload();
    } else if (which == RemoveId) {
        if (!recorded) {
            message = L"削除する番号はありません";
            warning = 1;
        } else if (!confirming) {
            confirming = warning = 1;
            message = L"もう一度「削除」を押すと登録が消えます";
        } else
            commit_number(0);
    } else if (which == SaveId) {
        confirming = 0;
        if (!pending) {
            warning = 1;
            message = L"01 から 99 の番号を入力してください";
        } else
            commit_number(pending);
    } else {
        confirming = 0;
        if (which == Lower || which == Higher) {
            if (which == Lower && pending > 1)
                --pending;
            else if (which == Higher && pending < 99)
                ++pending;
            else
                warning = 1;
            number_keys = 0;
        } else if (which == 8) {
            pending /= 10;
            number_keys = !!pending;
        } else {
            U digit = which - '0';
            pending = number_keys ? pending * 10 + digit : digit;
            number_keys = !number_keys;
        }
        message = warning               ? L"設定できる範囲は 01 から 99 です"
                  : pending == recorded ? L"登録済みの値と同じです"
                                        : L"変更を反映するには「保存」を押してください";
    }
    refresh();
}
static void key(U k) {
    if (k == 38)
        action(Root);
    else if (k == 40)
        action(Child);
    else if (k == 37)
        action(Lower);
    else if (k == 39)
        action(Higher);
    else if (k == 0x71 || k == 13)
        action(SaveId);
    else if (k == 0x74)
        action(Reload);
    else if (k == 46)
        action(RemoveId);
    else if ((k >= '0' && k <= '9') || k == 8)
        action((int)k);
    else if (k >= 96 && k <= 105)
        action((int)k - 48);
}
static void button(H dc, int id, int pad_x, const W *caption, U fg, U bg) {
    const Target *t = &hitboxes[id];
    block(dc, t->x, t->y, t->width, t->height, pressed == id ? Deep : bg);
    text(dc, t->x + pad_x, t->y + 11, caption, pressed == id ? White : fg);
}
static void tree_line(H dc, int id, const W *caption) {
    const Target *t = &hitboxes[id];
    int on = selected == (id == Child ? item.value : tree.value);
    int x = t->x + (id == Child ? 31 : 16), y = t->y + 12;
    U ink = on ? Deep : Muted;
    if (on || pressed == id) {
        block(dc, t->x, t->y, t->width, t->height, Sky);
        block(dc, t->x, t->y, 3, t->height, Accent);
    }
    if (id == Root) {
        block(dc, x, y, 18, 12, ink);
        block(dc, x + 2, y + 2, 14, 8, Side);
        block(dc, x + 8, y + 12, 2, 3, ink);
        block(dc, x + 3, y + 15, 12, 2, ink);
    } else {
        block(dc, x - 13, y - 10, 1, 18, Muted);
        block(dc, x - 13, y + 7, 9, 1, Muted);
        block(dc, x, y + 1, 17, 15, Teal);
        block(dc, x + 3, y + 4, 11, 4, Light);
        block(dc, x + 11, y + 11, 3, 2, White);
    }
    text(dc, x + 26, y, caption, ink);
}
static void number_plate(H dc, int x, U value, U fg, U bg) {
    W number[3] = {'-', '-', 0};
    if (value)
        digits(number, value, 2);
    block(dc, x, 133, 159, 50, bg);
    for (int i = 0; i < 2; ++i) {
        W digit[2] = {number[i], 0};
        block(dc, x + 37 + i * 46, 139, 39, 38, White);
        text(dc, x + 52 + i * 46, 150, digit, fg);
    }
}
static void paint(H dc) {
    Rect r = area();
    block(dc, 0, 0, r.right, r.bottom, White);
    block(dc, 0, 0, 250, r.bottom, Side);
    block(dc, 249, 0, 1, r.bottom, Edge);
    block(dc, 0, 0, 250, 54, Ink);
    text(dc, 22, 19, L"デバイス一覧", White);
    text(dc, 165, 19, ARCH, 0xb5deff);
    tree_line(dc, Root, L"仮想ルート");
    tree_line(dc, Child, friendly);
    text(dc, 22, 211, L"上下キー  装置の選択", Muted);
    text(dc, 22, 237, L"左右キー  番号の変更", Muted);
    text(dc, 22, 270, L"Esc       終了", Muted);
    block(dc, 275, 78, 488, 1, Edge);
    if (selected == item.value) {
        text(dc, 275, 17, friendly, Ink);
        text(dc, 275, 45, device_id, Muted);
        block(dc, 646, 22, 117, 33, Light);
        block(dc, 662, 35, 7, 7, Teal);
        text(dc, 679, 31, L"接続中", Teal);
        text(dc, 275, 102, L"管理番号", Deep);
        text(dc, 604, 102, recorded ? L"登録済み" : L"未登録", Muted);
        number_plate(dc, 275, pending, Deep, Sky);
        number_plate(dc, 604, recorded, Teal, recorded ? Light : Side);
        button(dc, Lower, 17, L"-", Deep, Side);
        button(dc, Higher, 17, L"+", Deep, Side);
        button(dc, SaveId, 35, L"保存  F2", White, Accent);
        button(dc, Reload, 23, L"再読込  F5", Deep, Side);
        button(dc, RemoveId, 38, confirming ? L"削除を実行" : L"削除  Del",
               confirming ? White : Rose, confirming ? Rose : SoftRose);
    } else {
        text(dc, 275, 17, L"仮想ルート", Ink);
        text(dc, 275, 45, tree_id, Muted);
        text(dc, 275, 101, L"接続している装置", Muted);
        block(dc, 275, 134, 488, 73, Side);
        block(dc, 275, 134, 4, 73, Teal);
        text(dc, 297, 148, friendly, Ink);
        text(dc, 297, 176, device_id, Muted);
    }
    block(dc, 275, 265, 488, 1, Edge);
    text(dc, 275, 280, message, warning ? Rose : Teal);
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
        CHECK(dc && SetBkMode(dc, 1), 40);
        paint(dc);
        CHECK(EndPaint(h, &p), 41);
        return 0;
    }
    if (event == 256) {
        key((U)w);
        return 0;
    }
    if (event == 0x201 || event == 0x202) {
        int target = hit((short)l, (short)(l >> 16));
        if (event == 0x201 && target) {
            pressed = target;
            SetCapture(h);
            refresh();
        } else if (event == 0x202 && pressed) {
            int was = pressed;
            pressed = 0;
            ReleaseCapture();
            if (was == target)
                action(target);
            else
                refresh();
        }
        return 0;
    }
    return DefWindowProcW(h, event, w, l);
}
void start(void) {
    open_inventory();
    reload();
    static Class c;
    c.instance = instance = GetModuleHandleW(0);
    c.name = L"Inchiki.Inventory";
    c.proc = procedure;
    CHECK(RegisterClassW(&c), 42);
    window = CreateWindowExW(0, c.name, L"デバイスの管理", 0x00cf0000, Left, Top, Width, Height, 0,
                             0, instance, 0);
    CHECK(window, 43);
    ready = 1;
    ShowWindow(window, 5);
    refresh();
    while (!closing) {
        Message m;
        int rc = GetMessageW(&m, 0, 0, 0);
        CHECK(rc >= 0, 44);
        if (!rc)
            break;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ready = 0;
    CHECK(DestroyWindow(window), 45);
    close_inventory();
    ExitProcess(0);
}
