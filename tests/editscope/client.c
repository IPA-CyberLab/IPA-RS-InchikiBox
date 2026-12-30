// The parent changes the edit during a deletion. Check both the
// insertion that follows it and the state exposed by a single undo.
static void on_event(unsigned event);
#define FIELD_EVENT(event) on_event(event)
#include "../multiline/field.h"
static int action;
static void on_event(unsigned event) {
    if (!action || event != 0x300)
        return;
    int which = action;
    action = 0;
    if (which == 1)
        msg(SetText, 0, (Q)L"新規");
    else if (which == 2)
        msg(SetSel, 0, 0);
    else if (which == 3)
        msg(SetSel, 0, 2);
    else {
        msg(SetSel, 0, 1);
        msg(Replace, 1, (Q)L"Q");
    }
}
static void sample(int which) {
    CHECK(msg(SetText, 0, (Q)L"abcde"), 7);
    msg(SetSel, 1, 3);
    action = which;
    msg(Replace, 1, (Q)L"XY");
    CHECK(!action, 8);
    snapshot();
    notifications();
    note(msg(CanUndo, 0, 0));
    note(msg(Undo, 0, 0));
    snapshot();
    notifications();
    note(msg(CanUndo, 0, 0));
}
void start(void) {
    open_field(0x1040, 240, 96);
    for (int i = 1; i <= 4; ++i)
        sample(i);
    done();
}
