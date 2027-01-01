#include "../ctrlfont/api.h"
enum {
    CbAdd = 0x143,
    CbCur = 0x147,
    CbSet = 0x14e,
    CbShow = 0x14f,
    CbDropRect = 0x152,
    CbSetHeight = 0x153,
    CbHeight = 0x154,
    LbAdd = 0x180,
    LbSet = 0x186,
    LbCur = 0x188,
    LbTop = 0x18e,
    LbSetTop = 0x197,
    LbRect = 0x198,
    LbSetHeight = 0x1a0,
    LbHeight = 0x1a1,
    LbPoint = 0x1a9,
    Visible = 0x10000000,
    FreeHeight = 0x100
};
static inline int read_item(H c, U msg, Word index) {
    return (int)SendMessageW(c, msg, index, 0);
}
static inline int area_height(H c) {
    Rect r;
    CHECK(GetClientRect(c, &r), 16);
    return r.bottom - r.y;
}
