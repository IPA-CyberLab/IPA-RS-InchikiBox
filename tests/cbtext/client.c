#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    append(c, L"麦");
    append(c, L"林檎");
    append(c, L"AbCD");
    append(c, L"");
    U indexes[] = {0, 1, 2, 3, 4, 5, -2, -1};
    for (U i = 0; i < COUNT(indexes); i++) {
        W t[32];
        for (U j = 0; j < 32; j++)
            t[j] = 0x5555;
        OBS(msg(c, GetLength, indexes[i]));
        OBS(send(c, GetText, indexes[i], (Word)t));
        for (U j = 0; j < 6; j++)
            note(t[j]);
    }
    finish_tree(p);
}
