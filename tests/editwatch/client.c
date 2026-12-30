// Observe each stage from the parent while the notification is live.
static void during(unsigned int event);
#define FIELD_EVENT(event) during(event)
#include "../multiline/field.h"
static int recording;
static void during(D event) {
    if (!recording || !(event == 0x300 || event == 0x400 || event == 0x501))
        return;
    W text[24] = {0};
    D n = msg(GetText, COUNT(text), (Q)text);
    CHECK(n < COUNT(text), 7);
    note(event);
    note(n);
    note(checksum(text, n));
    note(msg(GetSel, 0, 0));
}
static void run(int which, const W *change) {
    msg(SetText, 0, (Q)L"ABCDE");
    msg(SetSel, 1, 3);
    msg(Limit, which == 1 ? 4 : 100, 0);
    recording = 1;
    msg(Replace, 1, (Q)change);
    recording = 0;
    note(0);
    snapshot();
}
void start(void) {
    open_field(0x1080, 284, 114);
    msg(SetText, 0, (Q)L"X\r\nY");
    D a = msg(Pos, 0, 0), b = msg(Pos, 3, 0);
    int h = (int)(b >> 16) - (int)(a >> 16);
    CHECK(h > 0 && h <= 98, 8);
    int r[4] = {2, 2, 238, 2 + h};
    msg(SetRectNP, 0, (Q)r);
    run(0, L"X");
    run(1, L"XYZ");
    run(2, L"X\r\nY");
    done();
}
