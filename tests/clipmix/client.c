#include "../clipmeta/api.h"
// Distinct ASCII contents make the synthesis source visible regardless of ACP.
static void observe(D a, D b) {
    CHECK(EmptyClipboard(), 7);
    D ids[] = {a, b};
    for (D i = 0; i < 2 && ids[i]; i++) {
        D format = ids[i];
        if (format == UnicodeText)
            put(format, L"W", 4);
        else
            put(format, format == AnsiText ? "A" : "O", 2);
    }
    reopen(window);
    note(CountClipboardFormats());
    D f = 0;
    for (D i = 0; i < 5; i++) {
        if (!i || f)
            f = EnumClipboardFormats(f);
        note(f);
    }
    D formats[] = {AnsiText, OemText, UnicodeText};
    D sequence = GetClipboardSequenceNumber();
    for (D i = 0; i < COUNT(formats); i++) {
        H h = GetClipboardData(formats[i]);
        const Byte *p = h ? GlobalLock(h) : 0;
        note(!!p);
        note(p ? *p : 0);
        if (p)
            GlobalUnlock(h);
    }
    note(GetClipboardSequenceNumber() - sequence);
}
void start(void) {
    begin();
    observe(AnsiText, OemText);
    observe(OemText, AnsiText);
    observe(UnicodeText, OemText);
    observe(OemText, UnicodeText);
    observe(AnsiText, UnicodeText);
    observe(UnicodeText, AnsiText);
    observe(UnicodeText, 0);
    done();
}
