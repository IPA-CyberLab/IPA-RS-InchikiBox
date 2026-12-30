// Inspect only update messages addressed to our own disposable test window.
// Classify reserved values without writing HWNDs or memory addresses.
#include "../clipmeta/api.h"
typedef struct {
    H hwnd;
    D msg;
    Q wp, lp;
    D time, x, y, pad;
} Msg;
enum { Update = 0x31d };
API int AddClipboardFormatListener(H);
API int RemoveClipboardFormatListener(H);
API int PeekMessageW(Msg *, H, D, D, D);
static D binary;
static D kind(Q value) {
    if (!value)
        return 0;
    if (value == (Q)window)
        return 1;
    if (value == binary)
        return 2;
    if (value == GetClipboardSequenceNumber())
        return 3;
    if (value == 1 || value == 7 || value == 13 || value == 16)
        return 10 + (D)value;
    return 4;
}
static void observe(D first, D second) {
    CHECK(OpenClipboard(window) && GetClipboardOwner() == window, 20);
    if (first != ~0u)
        CHECK(EmptyClipboard(), 7);
    D kinds[] = {first, second};
    for (D i = 0; i < COUNT(kinds); i++) {
        D f = kinds[i];
        if (f && f != ~0u) {
            if (f == UnicodeText)
                put(f, L"X", 4);
            else
                put(f, "Y", 2);
        }
    }
    CHECK(CloseClipboard() && GetClipboardOwner() == window, 20);
    Msg m = {0};
    note(PeekMessageW(&m, window, Update, Update, 0));
    note(m.hwnd == window);
    note(kind(m.wp));
    note(kind(m.lp));
    note(PeekMessageW(&m, window, Update, Update, 1));
    note(m.hwnd == window);
    note(kind(m.wp));
    note(kind(m.lp));
    note(m.msg == Update);
    D extra = 0;
    while (PeekMessageW(&m, window, Update, Update, 1))
        CHECK(++extra < 10, 9);
    note(extra);
}
void start(void) {
    begin();
    binary = RegisterClipboardFormatW(L"IB.通知");
    CHECK(binary && CloseClipboard() && AddClipboardFormatListener(window), 8);
    observe(~0u, 0);
    observe(0, 0);
    observe(13, 0);
    observe(13, 13);
    observe(1, 0);
    observe(7, 0);
    observe(binary, 0);
    observe(binary, 13);
    observe(0, 0);
    CHECK(RemoveClipboardFormatListener(window), 10);
    CHECK(OpenClipboard(window) && GetClipboardOwner() == window, 20);
    done();
}
