#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight | Extended);
    seed(c, 3);
    U m[] = {SetCur,  GetSel, GetSelCount, GetLength, GetData,
             SetData, SetTop, SetAnchor,   SetCaret,  DeleteString};
    for (U i = 0; i < COUNT(m); i++) {
        OBS(msg(c, m[i], 6));
        OBS(msg(c, m[i], -1));
        OBS(msg(c, m[i], 0));
    }
    OBS(send(c, SetSel, 1, 6));
    OBS(send(c, SetSel, 1, -1));
    OBS(send(c, SetSel, 0, 0));
    OBS(send(c, SelItemRange, 1, code(6, 8)));
    OBS(send(c, SelItemRangeEx, 5, 9));
    OBS(send(c, SetHeight, 0, 300));
    OBS(msg(c, Reset, 0));
    finish_tree(p);
}
