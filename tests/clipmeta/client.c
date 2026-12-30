#include "api.h"
static D base;
static D kind(H h) {
    return h == window ? 1 : h ? 2 : 0;
}
static void observe(void) {
    D order[] = {OemText, AnsiText, UnicodeText, Locale}, other[] = {2, 8};
    note(kind(GetOpenClipboardWindow()));
    note(kind(GetClipboardOwner()));
    note(CountClipboardFormats());
    note(GetPriorityClipboardFormat(order, COUNT(order)));
    note(GetPriorityClipboardFormat(other, COUNT(other)));
    note(GetClipboardSequenceNumber() - base);
    for (D i = 0; i < COUNT(order); i++)
        note(IsClipboardFormatAvailable(order[i]));
    D f = 0;
    for (D i = 0; i < 5; i++) {
        if (!i || f)
            f = EnumClipboardFormats(f);
        note(f);
    }
}
void start(void) {
    begin();
    base = GetClipboardSequenceNumber();
    observe();
    put(UnicodeText, L"試験", 6);
    observe();
    CHECK(CloseClipboard() && GetClipboardOwner() == window, 20);
    observe();
    CHECK(OpenClipboard(0) && GetClipboardOwner() == window, 20);
    observe();
    CHECK(EmptyClipboard(), 7);
    observe();
    CHECK(CloseClipboard(), 8);
    CHECK(OpenClipboard(window), 20);
    CHECK(EmptyClipboard(), 9);
    observe();
    done();
}
