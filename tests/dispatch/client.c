// A CRT-free shipping desk. Sample tariffs are purely illustrative.
// Prices live in the combo's pointer-sized item data. Both sides of the
// wire and the persistent file carry the selected UTF-16 labels.
#include "../form/api.h"
#define DESK L"配送手配 " HERE
#define RECEIVER L"配送手配 " OTHER
#define FILE_NAME (compact ? L"配送見本.txt" : HERE L"配送票.txt")
API const W *GetCommandLineW(void);
enum {
    Add = 0x143,
    Current = 0x147,
    Choose = 0x14e,
    Item = 0x150,
    Price = 0x151,
    Height = 0x153,
    Open = 0x157,
    Kind = 0x6210,
    First = 10,
    Fields = 4,
    Fee = 14,
    Feedback,
    Incoming,
    Store,
    Relay
};
typedef struct {
    const W *label;
    U price;
} Option;
static const Option destination[] = {
    {L"東京", 450}, {L"横浜", 480}, {L"名古屋", 600}, {L"京都", 620}, {L"大阪", 650},
    {L"神戸", 680}, {L"広島", 730}, {L"福岡", 880},   {L"札幌", 960}, {0, 0}};
static const Option service[] = {{L"通常便", 0}, {L"速達便", 220}, {L"冷蔵便", 340}, {0, 0}};
static const Option size[] = {{L"小箱", 0}, {L"中箱", 160}, {L"大箱", 350}, {0, 0}};
static const Option time[] = {
    {L"指定なし", 0}, {L"午前中", 0},   {L"12～14時", 0}, {L"14～16時", 0},
    {L"16～18時", 0}, {L"18～20時", 0}, {L"19～21時", 0}, {0, 0}};
static const Option *const options[] = {destination, service, size, time};
static H instance, window, boxes[Fields];
static int live, compact;
#include "paint.h"
#include "slip.h"
static void feedback(const W *s) {
    CHECK(SetDlgItemTextW(window, Feedback, s), 35);
}
static void command(U id, U code, H source) {
    if (!live || !source || GetDlgItem(window, id) != source)
        return;
    if (id >= First && id < First + Fields) {
        if (code == 1) {
            quote();
            feedback(L"配送条件を変更しました");
        }
        return;
    }
    if (code || (id != Store && id != Relay))
        return;
    Slip slip;
    U bytes = capture(&slip);
    if (id == Store)
        feedback(store(&slip, bytes) ? L"保存しました" : L"保存できません");
    else
        feedback(transmit(&slip, bytes) ? OTHER L"に送りました" : L"送信できません");
}
static Word root(H h, U m, Word w, Word l) {
    switch (m) {
    case 0x111:
        command((W)w, (W)(w >> 16), (H)l);
        return 0;
    case 0x4a:
        return live ? receive((H)w, (const Envelope *)l) : 0;
    case 20:
        return 1;
    case 15:
        paint(h);
        return 0;
    case 16:
        live = 0;
        CHECK(DestroyWindow(h), 9);
        return 0;
    case 2:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static H child(U id, const W *cls, const W *title, U style, int x, int y, int width, int height) {
    if (compact) {
        x = y = 0;
        width = 120;
        if (height > 90)
            height = 90;
    }
    H h = CreateWindowExW(0, cls, title, 0x50000000 | style, x, y, width, height, window,
                          (H)(Word)id, instance, 0);
    CHECK(h && GetDlgItem(window, id) == h, 40 + id);
    return h;
}
static void controls(void) {
    for (U i = 0; i < Fields; i++) {
        H c = boxes[i] = child(First + i, L"COMBOBOX", L"", 3 | Tab, 20 + 220 * (i % 2),
                               83 + 128 * (i / 2), 204, 224);
        for (U j = 0; options[i][j].label; j++) {
            const Option *o = &options[i][j];
            CHECK(SendMessageW(c, Add, 0, (Word)o->label) == j, 20);
            CHECK(SendMessageW(c, Price, j, ((Word)Kind << 32) | o->price) == 1, 21);
        }
        CHECK(!SendMessageW(c, Height, 0, 22), 22);
        CHECK(!SendMessageW(c, Choose, 0, 0), 23);
    }
    child(Fee, L"STATIC", L"", 0, 302, 136, 70, 20);
    child(Feedback, L"STATIC", L"", 0, 20, 257, 225, 22);
    child(Incoming, L"STATIC", L"まだ届いていません", 0, 126, 305, 330, 22);
    child(Store, L"BUTTON", L"保存", Tab, 248, 248, 92, 34);
    child(Relay, L"BUTTON", L"送信", Tab | 1, 352, 248, 92, 34);
    feedback(restore());
    quote();
    live = 1;
}
static int shortcut(const Message *m) {
    if (m->msg != 256)
        return 0;
    H focus = GetFocus();
    if (m->wp == 27) {
        for (U i = 0; i < Fields; i++)
            if (SendMessageW(boxes[i], Open, 0, 0))
                return 0;
        H peer = FindWindowW(RECEIVER, 0);
        if (peer)
            CHECK(PostMessageW(peer, 16, 0, 0), 15);
        live = 0;
        CHECK(DestroyWindow(window), 16);
    } else if (m->wp == 9) {
        H next = GetNextDlgTabItem(window, focus == window ? 0 : focus, GetKeyState(16) < 0);
        if (next)
            SetFocus(next);
    } else if (m->wp == 'S' && GetKeyState(17) < 0) {
        SendMessageW(GetDlgItem(window, Store), Click, 0, 0);
    } else
        return 0;
    return 1;
}
#include "check.h"
void start(void) {
    const W *line = GetCommandLineW();
    int reopen = ends(line, L"--reopen");
    compact = reopen || ends(line, L"--check");
    instance = GetModuleHandleW(0);
    static Class c;
    c.instance = instance;
    c.name = DESK;
    c.proc = root;
    CHECK(RegisterClassW(&c), 1);
    window =
        CreateWindowExW(0, DESK, DESK, 0x80000000, compact ? -150 : Origin, compact ? -100 : 20,
                        compact ? 128 : 464, compact ? 90 : 344, 0, 0, instance, 0);
    CHECK(window, 2);
    controls();
    ShowWindow(window, 8);
    if (compact)
        check_dispatch(reopen);
    CHECK(UpdateWindow(window), 6);
#ifndef _M_ARM64
    CHECK(SetForegroundWindow(window), 7);
#endif
    Message m;
    int ok;
    while ((ok = GetMessageW(&m, 0, 0, 0)) > 0) {
        if (shortcut(&m))
            continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ExitProcess(ok == 0 ? 0 : 8);
}
