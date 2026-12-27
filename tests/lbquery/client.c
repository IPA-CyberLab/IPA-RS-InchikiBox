#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 3);
    U m[] = {SetCur,    GetCur, GetSel,    GetSelCount, GetLength,   GetData,
             GetHeight, SetTop, SetAnchor, SetCaret,    DeleteString};
    for (U i = 0; i < COUNT(m); i++) {
        OBS(msg(c, m[i], 6));
        OBS(msg(c, m[i], 0));
    }
    OBS(search(c, FindString, -1, L"a"));
    OBS(search(c, FindString, -1, L"松"));
    OBS(search(c, InsertString, -2, L"松"));
    OBS(search(c, InsertString, 20, L"桃"));
    OBS(msg(c, SetCur, -1));
    OBS(msg(c, SetCount, 1));
    OBS(send(c, SetHeight, 0, 0));
    OBS(send(c, SetHeight, 0, 256));
    OBS(msg(c, Reset, 0));
    finish_tree(p);
}
