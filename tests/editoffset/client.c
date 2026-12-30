// Offsets relative to this control's first wrap. Check whether the
// optional CR CR LF affects indices, selections and editing across a wrap.
#include "../multiline/field.h"
static const W whole[] = L"012345678901234567890123456789012345678901234567890123456789";
static D wrap;
static void readback(void) {
    W text[256];
    D n = msg(GetText, COUNT(text), (Q)text);
    CHECK(n < COUNT(text) && !text[n], 7);
    D first = msg(LineIndex, 1, 0);
    D sel = msg(GetSel, 0, 0);
    note(first == wrap);
    note(first == wrap + 3);
    note(msg(LineLength, 0, 0) == wrap);
    note(msg(LineFrom, wrap, 0));
    note(msg(LineFrom, wrap + 2, 0));
    note((W)sel == wrap);
    note((W)sel == wrap + 3);
    note(n == msg(Length, 0, 0));
    note(n > wrap + 2 && text[wrap] == 13 && text[wrap + 1] == 13 && text[wrap + 2] == 10);
    D used = 0, where = 0;
    for (D i = 0; i < n; i++) {
        if (i + 2 < n && text[i] == 13 && text[i + 1] == 13 && text[i + 2] == 10) {
            i += 2;
            continue;
        }
        if (text[i] == 'Z')
            where = used + 1;
        used++;
    }
    note(used);
    note(where == wrap + 1);
    note(where == wrap + 2);
}
void start(void) {
    open_field(0x1040, 120, 130);
    CHECK(msg(SetText, 0, (Q)whole), 8);
    wrap = msg(LineIndex, 1, 0);
    CHECK(wrap > 3 && wrap + 4 < COUNT(whole), 9);
    msg(SetSel, wrap, wrap);
    readback();
    msg(FmtLines, 1, 0);
    readback();
    msg(SetSel, wrap + 1, wrap + 1);
    msg(Replace, 1, (Q)L"Z");
    readback();
    msg(FmtLines, 0, 0);
    readback();
    CHECK(msg(SetText, 0, (Q)whole), 10);
    msg(FmtLines, 1, 0);
    msg(SetSel, wrap + 3, wrap + 3);
    readback();
    msg(FmtLines, 0, 0);
    readback();
    CHECK(msg(SetText, 0, (Q)L"abc\r\r\ndef"), 11);
    note(msg(Length, 0, 0));
    note(msg(FmtLines, 0, 0));
    snapshot();
    notifications();
    done();
}
