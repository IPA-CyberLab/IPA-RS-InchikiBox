#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    seed(c, 3);
    U codes[] = {SetCur,    GetLength, GetData,  SetData,  SetTop,    DeleteString,
                 GetHeight, SetHeight, GetCount, GetWidth, LimitText, SetEditSel};
    for (U i = 0; i < COUNT(codes); i++) {
        OBS(msg(c, codes[i], 6));
        OBS(msg(c, codes[i], -1));
        OBS(msg(c, codes[i], 0));
    }
    OBS(msg(c, EditSel, 0));
    OBS(msg(c, Reset, 0));
    finish_tree(p);
}
