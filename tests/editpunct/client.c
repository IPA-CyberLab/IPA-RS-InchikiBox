// A series of punctuation runs can expose differences between available
// break points and the glyph advances at those positions.
#include "../multiline/field.h"
static W text[128];
static D edge;
static void examine(W ch) {
    for (D i = 0; i < 96; i++)
        text[i] = '0';
    D prefix = edge - 4;
    text[prefix] = ch;
    CHECK(msg(SetText, 0, (Q)text), 10);
    note(msg(LineIndex, 1, 0) - prefix);
    text[prefix + 1] = ch;
    CHECK(msg(SetText, 0, (Q)text), 11);
    note(msg(LineIndex, 1, 0) - prefix);
    for (D i = prefix; i < edge; i++)
        text[i] = '0';
    text[edge] = ch;
    CHECK(msg(SetText, 0, (Q)text), 12);
    note(msg(LineIndex, 1, 0) - edge);
    note(msg(LineIndex, 2, 0) - msg(LineIndex, 1, 0));
}
void start(void) {
    open_field(0x1040, 120, 130);
    for (D i = 0; i < 96; i++)
        text[i] = '0';
    CHECK(msg(SetText, 0, (Q)text), 8);
    edge = msg(LineIndex, 1, 0);
    CHECK(edge >= 5 && edge < 40, 9);
    const W chars[] = L"-/\\._,:;()[]<>+!?~%=|@";
    for (D i = 0; chars[i]; i++)
        examine(chars[i]);
    notifications();
    done();
}
