#include "field.h"
void start(void) {
    open_field(0x10c0, 364, 128);
    snapshot();
    note(msg(Code, 0, 0));
    note(msg(Code, 13, 0));
    note(msg(GetLimit, 0, 0));
    note(msg(SetText, 0, (Q)L"ab\r\n東京\r\n\r\nZ\r\n"));
    snapshot();
    notifications();
    for (D i = 0; i < 6; i++) {
        W text[10] = {9, 0xffff, 0xffff, 0xffff, 0xffff};
        Q at = msg(LineIndex, i, 0);
        note(at);
        D n = msg(GetLine, i, (Q)text);
        CHECK(n < COUNT(text), 7);
        note(n);
        note(checksum(text, n));
        note(text[n]);
    }
    for (D i = 0; i <= 15; i++) {
        note(msg(LineFrom, i, 0));
        note(msg(LineLength, i, 0));
    }
    for (D i = 0; i <= 4; i++) {
        msg(SetSel, i, 6 + i);
        note(msg(LineFrom, ~0ull, 0));
        note(msg(LineIndex, ~0ull, 0));
        note(msg(LineLength, ~0ull, 0));
    }
    W small[3] = {1, 0x55, 0x66};
    note(msg(GetLine, 1, (Q)small));
    note(small[0]);
    note(small[1]);
    msg(Limit, 0, 0);
    note(msg(GetLimit, 0, 0));
    done();
}
