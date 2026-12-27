#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    seed(c, 5);
    note(msg(c, GetExtended, 0));
    note(msg(c, GetExtent, 0));
    note(msg(c, GetWidth, 0));
    U input[] = {1, 5, 2, 0, 0, 10, -1};
    for (U i = 0; i < COUNT(input); i++) {
        note(msg(c, SetExtended, input[i]));
        note(msg(c, GetExtended, 0));
        if (i + 1 < COUNT(input)) {
            note(msg(c, SetExtent, input[i] * 20));
            note(msg(c, GetExtent, 0));
        }
    }
    note(msg(c, LimitText, 11));
    note(send(c, SetEditSel, 0, 3));
    note(msg(c, EditSel, 0));
    finish_tree(p);
}
