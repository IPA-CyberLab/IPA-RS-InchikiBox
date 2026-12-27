#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, 0);
    both(SendMessageW(c, GetData, 0, 0));
    both(SendMessageW(c, SetData, -1, 0x1234567812345678ull));
    seed(c, 4);
    for (U i = 0; i < 4; i++) {
        both(SendMessageW(c, GetData, i, 0));
        both(SendMessageW(c, SetData, i, 0x80001234abc00001ull + i));
    }
    note(search(c, InsertString, 1, L"中"));
    for (U i = 0; i < 6; ++i)
        both(SendMessageW(c, GetData, i, 0));
    note(msg(c, DeleteString, 3));
    for (U i = 0; i < 5; ++i)
        both(SendMessageW(c, GetData, i, 0));
    both(SendMessageW(c, SetData, 4, 127));
    both(SendMessageW(c, SetData, -1, 0x12121212654321ull));
    for (U i = 0; i < 4; ++i)
        both(SendMessageW(c, GetData, i, 0));
    note(msg(c, Reset, 0));
    seed(c, 2);
    both(SendMessageW(c, GetData, 0, 0));
    finish_tree(p);
}
