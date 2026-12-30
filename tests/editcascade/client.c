// The parent's handler may synchronously issue a message, even while
// the original EM_REPLACESEL is in progress.
static void observe(unsigned event);
#define FIELD_EVENT(event) observe(event)
#include "../multiline/field.h"
static int action;
static H other;
static void observe(unsigned event) {
    if (!action || event != 0x300)
        return;
    int which = action;
    action = 0;
    snapshot();
    if (which == 1)
        CHECK(SendMessageW(other, SetText, 0, (Q)L"second field"), 9);
    if (which == 2)
        msg(SetText, 0, (Q)L"別の本文");
    if (which == 3)
        msg(SetSel, 0, 0);
    if (which == 4)
        msg(Limit, 4, 0);
}
static void cascade(int which) {
    msg(Limit, 128, 0);
    msg(SetText, 0, (Q)L"ABCDE");
    msg(SetSel, 1, 3);
    action = which;
    msg(Replace, 1, (Q)L"東京\r\nZ");
    CHECK(action == 0, 10);
    snapshot();
    notifications();
    note(msg(CanUndo, 0, 0));
    note(SendMessageW(other, Length, 0, 0));
}
void start(void) {
    open_field(0x1040, 244, 100);
    other = CreateWindowExW(0, L"EDIT", L"", 0x50810004, 14, 120, 242, 60, root, (H)24,
                            GetModuleHandleW(0), 0);
    CHECK(other, 7);
    for (D i = 1; i <= 4; i++)
        cascade(i);
    done();
}
