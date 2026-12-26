#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"ab日本語cd", 0);
    U v[][2] = {{0, 0},       {1, 1},      {1, 6},       {5, 3},   {10, 12}, {2, 12},
                {4, -1},      {-1, 3},     {6, -1},      {-1, -1}, {-2, 0},  {3, -3},
                {0, 0x10002}, {0, 0xffff}, {0x10001, 3}, {4, 3},   {-1, 0},  {0, -1}};
    for (U i = 0; i < COUNT(v); i++) {
        note(choose(h, v[i][0], v[i][1]));
        U a = 99, b = 99;
        note(SendMessageW(h, GetSel, (Word)&a, (Word)&b));
        note(a);
        note(b);
        note(sel(h));
    }
    finish_tree(p);
}
