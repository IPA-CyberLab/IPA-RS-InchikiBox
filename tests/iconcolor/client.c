#include "../iconmono/api.h"
void start(void) {
    static const Byte mask[4] = {0x20, 0, 0x60, 0};
    static const Byte image[20] = {1,    2,    3,    4,    5,    6,    0, 0, 0, 0,
                                   0x12, 0x34, 0x56, 0xff, 0xff, 0xff, 0, 0, 0, 0};
    static const U translucent[6] = {0xff302010, 0x80402010, 0, 0xff070809, 0, 0x40081020};
    init(&dst, 3, 2, 24);
    H mod = GetModuleHandleW(0);
    H icon = CreateIcon(mod, 3, 2, 1, 24, mask, image);
    CHECK(icon, 20);
    for (U mode = 1; mode <= 3; mode++)
        render(icon, 0, 0, 0, 0, 0, mode);
    icon = roundtrip(icon);
    render(icon, 0, 0, 0, 0, 0, 3);
    CHECK(DestroyIcon(icon), 21);
    H bits = CreateBitmap(3, 2, 1, 32, translucent);
    H mono = CreateBitmap(3, 2, 1, 1, mask);
    CHECK(bits && mono, 22);
    IconInfo info = {1, 0, 0, mono, bits};
    icon = CreateIconIndirect(&info);
    CHECK(icon && DeleteObject(bits) && DeleteObject(mono), 23);
    for (U mode = 1; mode <= 3; mode++)
        render(icon, 0, 0, 0, 0, 0, mode);
    icon = roundtrip(icon);
    render(icon, 0, 0, 0, 0, 0, 3);
    CHECK(DestroyIcon(icon), 24);
    icon = CreateIcon(mod, 3, 2, 1, 32, mask, (const Byte *)translucent);
    CHECK(icon, 25);
    render(icon, 0, 0, 0, 0, 0, 3);
    CHECK(DestroyIcon(icon), 26);
    finish();
}
