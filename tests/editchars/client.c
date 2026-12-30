// Observe advances of printable ASCII independently of character bitmaps.
// The trailing X lets EM_POSFROMCHAR address a position after the last glyph.
#include "../multiline/field.h"
void start(void) {
    open_field(0xc0, 384, 128);
    W s[97];
    for (D i = 0; i < 95; ++i)
        s[i] = (W)(32 + i);
    s[95] = 'X';
    s[96] = 0;
    CHECK(msg(SetText, 0, (Q)s), 7);
    D previous = msg(Pos, 0, 0);
    for (D i = 1; i < 96; i++) {
        D next = msg(Pos, i, 0);
        CHECK(next != 0xffffffffu && (next >> 16) == (previous >> 16), 8);
        note((W)(next - previous));
        previous = next;
    }
    done();
}
