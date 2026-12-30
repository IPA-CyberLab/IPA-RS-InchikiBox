// InchikiBox limits and writeback on exhaustion. No Windows size claims.
#include "../iconmono/api.h"
static const Byte mask[4] = {0, 0, 0xc0, 0};
static const U pixels[4] = {1, 2, 3, 4};
static H make(void) {
    return CreateIcon(0, 2, 2, 1, 32, mask, (const Byte *)pixels);
}
void start(void) {
    H first = make(), slots[16];
    CHECK(first, 1);
    H original = first;
    for (unsigned round = 0; round < 4; round++) {
        slots[0] = first;
        for (unsigned i = 1; i < 16; i++) {
            slots[i] = CopyIcon(first);
            CHECK(slots[i] && slots[i] != first, 2);
        }
        CHECK(!make() && GetLastError() == 8, 3);
        CHECK(!CopyIcon(first) && GetLastError() == 8, 4);
        for (unsigned i = 0; i < 16; i++) {
            CHECK(DestroyIcon(slots[i]), 5);
            CHECK(!DestroyIcon(slots[i]) && GetLastError() == 1414, 6);
        }
        first = make();
        CHECK(first && first != original && !CopyIcon(original), 7);
    }
    for (unsigned i = 0; i < 15; i++) {
        slots[i] = CreateBitmap(2, 2, 1, 1, mask);
        CHECK(slots[i], 8);
    }
    IconInfo info = {7, 42, 37, first, original};
    CHECK(!GetIconInfo(first, &info) && GetLastError() == 8, 9);
    CHECK(info.icon == 7 && info.x == 42 && info.y == 37 && info.mask == first &&
              info.color == original,
          10);
    slots[15] = CreateBitmap(2, 2, 1, 1, mask);
    CHECK(slots[15] && !CreateBitmap(2, 2, 1, 1, mask), 11);
    for (unsigned i = 0; i < 16; i++)
        CHECK(DeleteObject(slots[i]), 12);
    CHECK(GetIconInfo(first, &info) && DestroyIcon(first), 13);
    CHECK(info.mask && info.color && info.mask != info.color, 14);
    info.icon = 0;
    CHECK(!CreateIconIndirect(&info) && GetLastError() == 50, 15);
    info.icon = 1;
    H second = CreateIconIndirect(&info);
    CHECK(second && DeleteObject(info.mask) && DeleteObject(info.color), 16);
    CHECK(!CreateIconIndirect(&info) && DestroyIcon(second), 17);
    H odd = CreateBitmap(2, 1, 1, 1, mask);
    IconInfo halves = {1, 0, 0, odd, 0};
    CHECK(odd && !CreateIconIndirect(&halves) && GetLastError() == 87, 18);
    CHECK(DeleteObject(odd), 19);
    U sent;
    CHECK(WriteFile(GetStdHandle(-11), "ICN", 3, &sent, 0) && sent == 3, 20);
    ExitProcess(0);
}
