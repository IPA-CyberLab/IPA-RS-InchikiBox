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
static void listen(int add) {
    SetLastError(Marker);
    note(add ? AddClipboardFormatListener(window) : RemoveClipboardFormatListener(window));
    note(GetLastError());
}
static void drain(void) {
    Msg m;
    D found = 0, invalid = 0;
    D present = PeekMessageW(&m, window, Update, Update, 0);
    while (PeekMessageW(&m, window, Update, Update, 1)) {
        CHECK(++found < 20, 9);
        invalid |= m.hwnd != window || m.msg != Update || m.wp || m.lp;
    }
    note(!!present);
    note(found);
    note(invalid);
}
static void close_test(void) {
    CHECK(CloseClipboard() && GetClipboardOwner() == window, 20);
    drain();
}
static void open_test(void) {
    CHECK(OpenClipboard(window) && GetClipboardOwner() == window, 20);
}
void start(void) {
    begin();
    close_test();
    listen(0);
    listen(1);
    listen(1);
    drain();
    open_test();
    drain();
    CHECK(EmptyClipboard(), 7);
    drain();
    put(UnicodeText, L"日本", 6);
    drain();
    put(UnicodeText, L"東京", 6);
    drain();
    close_test();
    open_test();
    drain();
    close_test();
    open_test();
    CHECK(EmptyClipboard(), 7);
    close_test();
    open_test();
    CHECK(EmptyClipboard(), 7);
    close_test();
    listen(0);
    listen(0);
    open_test();
    CHECK(EmptyClipboard(), 7);
    put(AnsiText, "Z", 2);
    close_test();
    listen(1);
    drain();
    open_test();
    CHECK(EmptyClipboard(), 7);
    CHECK(CloseClipboard(), 8);
    listen(0);
    drain();
    open_test();
    done();
}
