#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic);
    U styles[] = {Lower, Upper, Number};
    for (U i = 0; i < COUNT(styles); i++) {
        H h = edit(p, 10 + i, L"Aa日1", styles[i]);
        letters(h);
        choose(h, 0, -1);
        type(h, i == 2 ? L"a1- ３四9" : L"Aa日1");
        letters(h);
        choose(h, 0, -1);
        note(replace(h, 0, L"aaＢc7"));
        letters(h);
        note(!!SetWindowTextW(h, L"aBcＡｂ"));
        letters(h);
    }
    finish_tree(p);
}
