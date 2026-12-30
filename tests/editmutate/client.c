#include "../multiline/field.h"
static void state(void) {
    snapshot();
    notifications();
    note(msg(CanUndo, 0, 0));
}
void start(void) {
    open_field(0x1040, 242, 98);
    msg(SetText, 0, (Q)L"abc\r\ndef");
    msg(SetSel, 2, 6);
    msg(Replace, 1, (Q)L"XYZ");
    state();
    msg(Undo, 0, 0);
    state();
    msg(Undo, 0, 0);
    state();
    msg(SetSel, 2, 5);
    msg(Character, '?', 0);
    state();
    msg(Undo, 0, 0);
    state();
    msg(SetSel, 1, 1);
    msg(Replace, 1, (Q)L"XY");
    state();
    msg(Undo, 0, 0);
    state();
    msg(Undo, 0, 0);
    state();
    msg(SetSel, 1, 3);
    msg(Replace, 1, (Q)L"");
    state();
    msg(Undo, 0, 0);
    state();
    done();
}
