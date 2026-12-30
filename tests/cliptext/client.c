#include "../clipmeta/api.h"
static void text(D format) {
    CHECK(EmptyClipboard(), 7);
    if (format == UnicodeText)
        put(format, L"Az", 6);
    else
        put(format, "Az", 3);
    note(CountClipboardFormats());
    note(IsClipboardFormatAvailable(AnsiText));
    note(IsClipboardFormatAvailable(OemText));
    note(IsClipboardFormatAvailable(UnicodeText));
    reopen(window);
    note(CountClipboardFormats());
    D f = 0;
    for (D i = 0; i < 5; i++) {
        if (!i || f)
            f = EnumClipboardFormats(f);
        note(f);
    }
    D formats[] = {AnsiText, OemText, UnicodeText, Locale};
    for (D i = 0; i < COUNT(formats); i++) {
        H h = GetClipboardData(formats[i]);
        note(!!h);
        note(h && h == GetClipboardData(formats[i]));
        Q size = h ? GlobalSize(h) : 0;
        Byte *b = h ? GlobalLock(h) : 0;
        note(!!b);
        if (formats[i] == Locale) {
            note(size >= 4);
            note(b && size >= 4 && (b[0] || b[1]));
        } else if (formats[i] == UnicodeText) {
            note(size >= 6);
            note(b && size >= 6 && b[0] == 'A' && !b[1] && b[2] == 'z' && !b[3] && !b[4] && !b[5]);
        } else {
            note(size >= 3);
            note(b && size >= 3 && b[0] == 'A' && b[1] == 'z' && !b[2]);
        }
        if (b)
            GlobalUnlock(h);
    }
}
void start(void) {
    begin();
    text(UnicodeText);
    text(AnsiText);
    text(OemText);
    done();
}
