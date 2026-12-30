// Test saturation, rounding on both sides of half opacity and fully
// transparent pixels with nonzero color. Use two different DIB layouts.
#include "../iconmono/api.h"
static const Byte mask[4] = {0x50, 0, 0xa0, 0};
static const U image[8] = {0x00ff8140, 0x0180fe7f, 0x40f7a2f4, 0x7f73290f,
                           0x80402010, 0xa00bc1ef, 0xfe807060, 0xffecca35};
static void draw(Canvas *p, H icon, U flags, U base) {
    clear(p, base);
    note(!!DrawIconEx(p->dc, 0, 0, icon, 4, 2, 0, 0, flags));
    flush();
    for (U i = 0; i < 8; i++)
        note(get(p, i % 4, i / 4));
}
void start(void) {
    init(&dst, 4, 2, 24);
    init(&src, 4, -2, 32);
    H icon = CreateIcon(GetModuleHandleW(0), 4, 2, 1, 32, mask, (const Byte *)image);
    CHECK(icon, 20);
    for (U i = 0; i < 2; i++) {
        Canvas *p = i ? &src : &dst;
        draw(p, icon, 1, 0x73235688);
        draw(p, icon, 2, 0x73235688);
        draw(p, icon, 3, 0x73235688);
        draw(p, icon, 3, 0xffffffff);
    }
    IconInfo info;
    CHECK(GetIconInfo(icon, &info) && info.color && info.mask, 21);
    Description color;
    CHECK(GetObjectW(info.color, sizeof(color), &color) == __builtin_offsetof(Description, info),
          22);
    note(color.row);
    note(color.bits);
    H copy = CreateIconIndirect(&info);
    CHECK(copy && DeleteObject(info.color) && DeleteObject(info.mask) && DestroyIcon(icon), 23);
    draw(&dst, copy, 3, 0x235688);
    draw(&src, copy, 3, 0x73235688);
    CHECK(DestroyIcon(copy), 24);
    finish();
}
