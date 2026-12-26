#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    U values[] = {2, 3, 1, 0, ~0u, 0x10000, 0x10001, 0x8000, 0};
    for (U i = 0; i <= 9; i++)
        if (i != 8) {
            H c = button(p, 10 + i, i | Tab);
            for (U j = 0; j < COUNT(values); j++) {
                msg(c, SetCheck, values[j]);
                note(pressed(c));
            }
        }
    finish_tree(p);
}
