// Test printable characters one by one to avoid any horizontal scrolling.
// Each field is 10 * advance + the nearest index at floor(advance / 2).
#include "../caret/api.h"
typedef U D;
typedef H Q;
#include "../msipkg/report.h"
API Word SendMessageW(H, U, Word, Word);
void start(void) {
    H parent = popup(-340, -160);
    H edit = CreateWindowExW(0, L"EDIT", L"", 0x50000080, 0, 0, 72, 32, parent, (H)3,
                             GetModuleHandleW(0), 0);
    CHECK(edit, 4);
    for (U i = 32; i < 127; i++) {
        W letters[3] = {(W)i, 'X', 0};
        CHECK(SendMessageW(edit, 12, 0, (Word)letters), 5);
        U left = (W)SendMessageW(edit, 0xd6, 0, 0);
        U right = (W)SendMessageW(edit, 0xd6, 1, 0);
        CHECK(right > left && right - left < 64, 6);
        U hit = (W)SendMessageW(edit, 0xd7, 0, (4 << 16) | ((left + right) / 2));
        CHECK(hit <= 1, 7);
        if (pos)
            append(",");
        number(10 * (right - left) + hit);
    }
    CHECK(DestroyWindow(edit) && DestroyWindow(parent), 8);
    finish(0);
}
