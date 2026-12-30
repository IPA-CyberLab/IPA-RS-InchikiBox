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
// Compare the number of published formats to the update in our own
// message queue. Never read formats from another application.
static D binary[3];
static void sample(unsigned count, D text) {
    CHECK(OpenClipboard(window) && GetClipboardOwner() == window && EmptyClipboard(), 20);
    for (D i = 0; i < count; i++)
        put(binary[i], "x", 2);
    if (text == UnicodeText)
        put(text, L"日", 4);
    else if (text)
        put(text, "A", 2);
    note(CountClipboardFormats());
    D serial = GetClipboardSequenceNumber();
    CHECK(CloseClipboard() && GetClipboardOwner() == window, 20);
    D after = CountClipboardFormats();
    note(after);
    note(GetClipboardSequenceNumber() - serial);
    Msg m = {0};
    note(PeekMessageW(&m, window, Update, Update, 0));
    note(m.wp < 32 ? (D)m.wp : ~0u);
    note(m.wp == after);
    note(!m.lp && m.hwnd == window);
    note(PeekMessageW(&m, window, Update, Update, 1));
    note(m.wp == after && !m.lp && m.hwnd == window);
}
void start(void) {
    begin();
    for (D i = 0; i < COUNT(binary); i++) {
        W key[] = L"IB.試験0";
        key[5] += i;
        binary[i] = RegisterClipboardFormatW(key);
        CHECK(binary[i] >= 0xc000, 10);
    }
    CHECK(CloseClipboard() && AddClipboardFormatListener(window), 8);
    for (D i = 0; i <= COUNT(binary); i++) {
        sample(i, 0);
        sample(i, UnicodeText);
    }
    sample(0, AnsiText);
    sample(2, 7);
    CHECK(RemoveClipboardFormatListener(window), 11);
    CHECK(OpenClipboard(window) && GetClipboardOwner() == window, 20);
    done();
}
