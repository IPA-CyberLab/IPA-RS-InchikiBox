// Use the ordinary window message path, including command notifications
// to our own parent. Capture cursor endpoints in UTF-16 code units.
#include "../multiline/field.h"
static void position(D key) {
    msg(Key, key, 0);
    note(msg(GetSel, 0, 0));
}
static void typed(D ch) {
    msg(Character, ch, 0);
    snapshot();
}
void start(void) {
    open_field(0x10c0, 334, 90);
    CHECK(msg(SetText, 0, (Q)L"abcde\r\nxy\r\nmnopq"), 7);
    msg(SetSel, 4, 4);
    position(40);
    position(40);
    position(38);
    position(38);
    position(35);
    position(39);
    position(37);
    position(36);
    msg(SetSel, 8, 8);
    position(35);
    position(36);
    typed(8);
    notifications();
    note(msg(Undo, 0, 0));
    snapshot();
    msg(SetSel, 5, 5);
    position(46);
    snapshot();
    note(msg(Undo, 0, 0));
    snapshot();
    notifications();
    CHECK(msg(SetText, 0, (Q)L"新規"), 8);
    msg(SetSel, 2, 2);
    typed(13);
    typed(0x6771);
    typed(0x4eac);
    typed(9);
    typed('Z');
    notifications();
    msg(SetSel, 2, 4);
    msg(Replace, 1, (Q)L"\r\n本日\r\n");
    snapshot();
    note(msg(GetModify, 0, 0));
    note(msg(CanUndo, 0, 0));
    note(msg(Undo, 0, 0));
    snapshot();
    notifications();
    msg(ReadOnly, 1, 0);
    typed(13);
    typed(8);
    notifications();
    done();
}
