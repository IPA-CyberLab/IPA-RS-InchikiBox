// Distinguish an icon's stored bitmap from the result of drawing it.
// Compare a raw 24-bit image with a DDB and a user-writable DIB.
#include "../iconmono/api.h"
static const Byte mask[4] = {0x40, 0, 0x80, 0};
static const Byte colors[12] = {0x10, 0x20, 0x30, 0x7f, 0xe8, 0xaf,
                                0x1a, 0x61, 0x94, 0x50, 0xa0, 0xfe};
static void bitmap(H image) {
    Description d;
    CHECK(GetObjectW(image, sizeof d, &d) == __builtin_offsetof(Description, info), 21);
    note(d.bits);
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 22);
    H before = SelectObject(dc, image);
    note(!!before);
    if (!before) {
        // Selection can fail for a DDB whose format does not match
        // the display. There is no blit result in this case.
        CHECK(DeleteDC(dc), 23);
        return;
    }
    clear(&dst, 0x0a263f);
    note(!!BitBlt(D, 0, 0, 2, 2, dc, 0, 0, Copy));
    flush();
    for (U i = 0; i < 4; i++)
        note(get(&dst, i % 2, i / 2));
    CHECK(SelectObject(dc, before) == image && DeleteDC(dc), 24);
}
static void sample(H icon) {
    CHECK(icon, 25);
    IconInfo data;
    CHECK(GetIconInfo(icon, &data) && data.color && data.mask, 26);
    bitmap(data.color);
    CHECK(DeleteObject(data.color) && DeleteObject(data.mask), 27);
    render(icon, 0, 0, 0, 0, 0, 2);
    render(icon, 0, 0, 0, 0, 0, 3);
    H copy = CopyIcon(icon);
    CHECK(copy && DestroyIcon(icon), 28);
    render(copy, 0, 0, 0, 0, 0, 2);
    render(copy, 0, 0, 0, 0, 0, 3);
    CHECK(DestroyIcon(copy), 29);
}
void start(void) {
    init(&dst, 2, 2, 24);
    sample(CreateIcon(GetModuleHandleW(0), 2, 2, 1, 24, mask, colors));
    IconInfo data = {1, 0, 0, CreateBitmap(2, 2, 1, 1, mask), CreateBitmap(2, 2, 1, 24, colors)};
    CHECK(data.mask && data.color, 30);
    bitmap(data.color);
    sample(CreateIconIndirect(&data));
    CHECK(DeleteObject(data.color), 31);
    init(&src, 2, -2, 24);
    for (U i = 0; i < 4; i++) {
        const Byte *p = colors + 3 * i;
        put(&src, i % 2, i / 2, p[0] | p[1] << 8 | p[2] << 16);
    }
    CHECK(SelectObject(S, src.old) == src.bm, 32);
    data.color = src.bm;
    sample(CreateIconIndirect(&data));
    CHECK(SelectObject(S, src.bm) == src.old && DeleteObject(data.mask), 33);
    finish();
}
