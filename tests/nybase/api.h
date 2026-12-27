// Move the same style independently of its dimensions to distinguish
// screen-relative boundaries from distances to the frame or client.
#include "../nxbase/api.h"
static inline void fixed_strips(int x, int y, int w, int height, U style, U extended) {
    setup(parent_name, basic, 0, 0);
    H h = CreateWindowExW(extended, parent_name, L"左右の境界", style, x, y, w, height, 0, 0,
                          owner(), 0);
    CHECK(h, 71);
    ShowWindow(h, 8);
    Rect box;
    CHECK(GetWindowRect(h, &box), 72);
    add_rect(&box);
    const int sides[] = {1, 2, 3, 5, 6, 7, 8, -2, -3, -6, -7, -8};
    for (U i = 0; i < COUNT(sides); i++)
        scan(h, box, 1, sides[i]);
    finish_frame(h);
}
