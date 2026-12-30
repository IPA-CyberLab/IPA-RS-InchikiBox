// Exercise the pixel immediately before and after a glyph midpoint.
// The fractional position of an odd-width glyph has no exact pixel.
#include "../multiline/field.h"
void start(void) {
    open_field(0xc0, 368, 128);
    const W s[] = L"Ir*J0Cw%MW(,|^YX";
    CHECK(msg(SetText, 0, (Q)s), 7);
    for (D i = 0; i < 15; ++i) {
        D pos = msg(Pos, i, 0), next = msg(Pos, i + 1, 0);
        CHECK(next != 0xffffffffu && next > pos && next - pos < 64, 8);
        D mid = pos + (next - pos) / 2;
        note(next - pos);
        note(msg(CharAt, 0, pos));
        note(msg(CharAt, 0, mid - 1));
        note(msg(CharAt, 0, mid));
        note(msg(CharAt, 0, mid + 1));
        note(msg(CharAt, 0, next - 1));
    }
    notifications();
    done();
}
