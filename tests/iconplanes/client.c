// Compare one-plane 24-bit DDBs and 32-bit DDBs without per-pixel alpha.
// Preserve the high byte of the destination, including in the masked pixels.
#include "../iconmono/api.h"
static const Byte mask[2] = {0x50, 0};
static const Byte rgb[12] = {1, 2, 3, 0x54, 0x34, 0x12, 0xab, 0xcd, 0xef, 0xff, 0xff, 0xff};
static const U bgrx[4] = {0x030201, 0x123454, 0xefcdab, 0xffffff};
static void draw(H icon, U flags) {
    clear(&dst, 0xb5235688);
    note(!!DrawIconEx(D, 0, 0, icon, 0, 0, 0, 0, flags));
    flush();
    for (U x = 0; x < 4; x++)
        note(get(&dst, x, 0));
}
static void sample(H icon) {
    CHECK(icon, 20);
    for (U mode = 1; mode <= 3; mode++)
        draw(icon, mode);
    IconInfo info;
    Description color;
    CHECK(GetIconInfo(icon, &info) && info.color && info.mask, 21);
    CHECK(GetObjectW(info.color, sizeof(color), &color) == __builtin_offsetof(Description, info),
          22);
    note(color.row);
    note(color.bits);
    H second = CreateIconIndirect(&info);
    CHECK(second && DeleteObject(info.color) && DeleteObject(info.mask) && DestroyIcon(icon), 23);
    draw(second, 3);
    CHECK(DestroyIcon(second), 24);
}
static H indirect(U bits, const void *pixels) {
    IconInfo info = {1, 0, 0, CreateBitmap(4, 1, 1, 1, mask), CreateBitmap(4, 1, 1, bits, pixels)};
    CHECK(info.mask && info.color, 25);
    H icon = CreateIconIndirect(&info);
    CHECK(DeleteObject(info.color) && DeleteObject(info.mask), 26);
    return icon;
}
void start(void) {
    init(&dst, 4, -1, 32);
    H mod = GetModuleHandleW(0);
    sample(CreateIcon(mod, 4, 1, 1, 24, mask, rgb));
    sample(indirect(24, rgb));
    sample(CreateIcon(mod, 4, 1, 1, 32, mask, (const Byte *)bgrx));
    sample(indirect(32, bgrx));
    finish();
}
