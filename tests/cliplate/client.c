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
// Does the pending notification retain the count as of its own close?
static D binary;
static void publish(D what) {
    CHECK(OpenClipboard(window) && GetClipboardOwner() == window && EmptyClipboard(), 20);
    if (what & 1)
        put(binary, "x", 2);
    if (what & 2)
        put(UnicodeText, L"日", 4);
    D before = GetClipboardSequenceNumber();
    CHECK(CloseClipboard() && GetClipboardOwner() == window, 20);
    note(CountClipboardFormats());
    note(GetClipboardSequenceNumber() - before);
}
static void sample(D first, D second) {
    publish(first);
    publish(second);
    Msg m = {0};
    for (D i = 0; i < 2; i++) {
        D present = PeekMessageW(&m, window, Update, Update, 1);
        note(present);
        note(present && m.wp < 32 ? (D)m.wp : ~0u);
        note(present && !m.lp && m.hwnd == window && m.msg == Update);
    }
    D extra = 0;
    while (PeekMessageW(&m, window, Update, Update, 1))
        CHECK(++extra < 10, 9);
    note(extra);
}
void start(void) {
    begin();
    binary = RegisterClipboardFormatW(L"IB.待機");
    CHECK(binary && CloseClipboard() && AddClipboardFormatListener(window), 8);
    for (D i = 0; i < 4; i++) {
        sample(i, 3 - i);
        sample(i, i);
    }
    CHECK(RemoveClipboardFormatListener(window), 11);
    CHECK(OpenClipboard(window) && GetClipboardOwner() == window, 20);
    done();
}
