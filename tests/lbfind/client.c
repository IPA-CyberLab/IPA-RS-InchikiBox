#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    send(c, SetHeight, 0, 20);
    append(c, L"Alice");
    append(c, L"a");
    append(c, L"AL");
    append(c, L"あいう");
    append(c, L"");
    append(c, L"あ");
    append(c, L"ALICE");
    U at[] = {-1, 0, 1, 3, 5, 6, 7, 121, -2};
    for (U i = 0; i < COUNT(at); i++) {
        note(search(c, FindString, at[i], L"a"));
        note(search(c, FindExact, at[i], L"alice"));
        note(search(c, FindString, at[i], L"あ"));
        note(search(c, FindExact, at[i], L"あ"));
    }
    note(search(c, FindString, -1, L""));
    note(search(c, FindExact, -1, L""));
    note(search(c, FindString, -1, L"Alicex"));
    note(search(c, FindString, -1, L"い"));
    snapshot(c);
    U start[] = {-1, 0, 2, 3, 4, 6};
    for (U i = 0; i < COUNT(start); i++) {
        note(search(c, SelectString, start[i], L"AL"));
        snapshot(c);
    }
    note(search(c, SelectString, -1, L"未"));
    snapshot(c);
    finish_tree(p);
}
