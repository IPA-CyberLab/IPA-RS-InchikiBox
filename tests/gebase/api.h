// Locate all four edges of an unshown submenu. The owner is the only
// window touched. Compare a zero-length menu and NULL owner separately.
#include "../mbbase/api.h"
static inline void edge_hits(U mode) {
    H h = open_bar(0);
    H m = mode == 4 || mode == 6 ? make_menu(1) : drop;
    Rect r;
    CHECK(GetWindowRect(h, &r), 74);
    int w = r.right - r.x, height = r.bottom - r.y;
    for (int d = -1; d <= 12; ++d) {
        const int xs[] = {d, 7, w / 2, w - 1 - d, d, w - 1 - d};
        const int ys[] = {d, d, d, d, 35, height / 2};
        for (U i = 0; i < COUNT(xs); i++) {
            int x = mode == 2 ? d : mode == 3 ? w - 1 - d : xs[i];
            int y = mode == 1 ? height - 1 - d : ys[i];
            if (mode == 7)
                y = 48 + i;
            note(MenuItemFromPoint(mode == 5 || mode == 6 ? 0 : h, m, (Point){r.x + x, r.y + y}));
        }
    }
    if (m != drop)
        CHECK(DestroyMenu(m), 75);
    end_geometry(h);
}
