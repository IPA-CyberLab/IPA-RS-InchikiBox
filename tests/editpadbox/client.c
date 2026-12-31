// Single line EDIT. Observe margins separately from the optional window
// border, alignment and response to the EC_USEFONTINFO reset request.
#include "../caret/api.h"
typedef U D;
typedef H Q;
#include "../msipkg/report.h"
API Word SendMessageW(H, U, Word, Word);
static void field(U n) {
    if (pos)
        append(",");
    number((W)n);
}
static void inspect(H e) {
    Rect area = {0};
    U margins = SendMessageW(e, 0xd4, 0, 0);
    SendMessageW(e, 0xb2, 0, (Word)&area);
    U start = SendMessageW(e, 0xd6, 0, 0);
    U pos1 = SendMessageW(e, 0xd6, 1, 0);
    U near = SendMessageW(e, 0xd7, 0, (4 << 16) | 6);
    field(margins);
    field(margins >> 16);
    field(area.x);
    field(area.y);
    field(area.right);
    field(area.bottom);
    field(start);
    field(start >> 16);
    field(pos1);
    field(near);
}
static void sample(H owner, U style) {
    H edit = CreateWindowExW(0, L"EDIT", L"ABC", 0x50000000 | style, 0, 0, 72, 32, owner, (H)1,
                             GetModuleHandleW(0), 0);
    CHECK(edit, 4);
    inspect(edit);
    SendMessageW(edit, 0xd3, 3, (6 << 16) | 5);
    inspect(edit);
    SendMessageW(edit, 0xd3, 3, 0xffffffffu);
    inspect(edit);
    CHECK(DestroyWindow(edit), 5);
}
void start(void) {
    H root = popup(-310, -230);
    sample(root, 0x80);
    sample(root, 0x800080);
    sample(root, 1);
    sample(root, 2);
    CHECK(DestroyWindow(root), 6);
    finish(0);
}
