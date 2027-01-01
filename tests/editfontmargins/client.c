// Separate automatic margins from text advances. Only numbers leave the
// private controls. No host font names or addresses are reported.
#include "../editfont/api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U value) {
    if (pos)
        append(",");
    number(value);
}
static void read(H h) {
    U both = (U)SendMessageW(h, 0xd4, 0, 0);
    field((W)both);
    field(both >> 16);
}
static void inspect(H p, H dc, H font, int multi) {
    U metrics[15];
    H previous = SelectObject(dc, font);
    CHECK(previous && GetTextMetricsW(dc, metrics), 4);
    field(metrics[0]);                       // height
    field(metrics[5]);                       // average character width
    field((((Byte *)metrics)[55] & 4) != 0); // TMPF_TRUETYPE
    CHECK(SelectObject(dc, previous), 5);
    H h = child(p, 1, L"EDIT", L"AA", AutoH | (multi ? Multi | AutoV : 0), 0, 0, 156, 76);
    read(h);
    SendMessageA(h, SetFont, (Word)font, 0);
    CHECK(current(h) == font, 6);
    read(h);
    SendMessageW(h, Margins, 3, 0x00050003);
    read(h);
    SendMessageW(h, Margins, 3, 0xffffffff);
    read(h);
    SendMessageW(h, Margins, 3, 0x00050003);
    SendMessageW(h, SetFont, 0, 0);
    CHECK(!current(h), 7);
    read(h);
    SendMessageW(h, Margins, 3, 0xffffffff);
    read(h);
    CHECK(DestroyWindow(h), 8);
}
void start(void) {
    H p = root(DefWindowProcW), dc = CreateCompatibleDC(0);
    H big = large_font(),
      normal = CreateFontW(-16, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    H odd = CreateFontW(-18, 9, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    H system = GetStockObject(13);
    CHECK(big && normal && odd && system && dc, 3);
    for (int i = 0; i < 2; i++) {
        inspect(p, dc, big, i);
        inspect(p, dc, normal, i);
        inspect(p, dc, odd, i);
        inspect(p, dc, system, i);
    }
    CHECK(DeleteDC(dc) && DeleteObject(big) && DeleteObject(normal) && DeleteObject(odd) &&
              DestroyWindow(p),
          9);
    finish(0);
}
