#include "../ctrlfont/api.h"
enum {
    Multi = 4,
    AutoV = 64,
    AutoH = 128,
    Keep = 256,
    Visible = 0x10000000,
    Selection = 0xb0,
    Select = 0xb1,
    Format = 0xb2,
    Scroll = 0xb6,
    Lines = 0xba,
    LineStart = 0xbb,
    Replace = 0xc2,
    Undo = 0xc7,
    Tabs = 0xcb,
    First = 0xce,
    Margins = 0xd3,
    Pos = 0xd6,
    Hit = 0xd7
};
static inline U pos_at(H h, U at) {
    return (U)SendMessageW(h, Pos, at, 0);
}
static inline U index_at(H h, int x, int y) {
    return (U)SendMessageW(h, Hit, 0, (U)x + ((U)y << 16));
}
static inline Rect area(H c) {
    Rect r = {0};
    SendMessageW(c, Format, 0, (Word)&r);
    return r;
}
