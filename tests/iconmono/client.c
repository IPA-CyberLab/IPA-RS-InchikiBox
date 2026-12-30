// Four AND/XOR cases, rotated on the second line. Row padding is not data.
#include "api.h"
void start(void) {
    static const Byte mask[4] = {0x30, 0, 0xc0, 0};
    static const Byte image[4] = {0x50, 0, 0xa0, 0};
    init(&dst, 4, -2, 32);
    H first = CreateIcon(GetModuleHandleW(0), 4, 2, 1, 1, mask, image);
    CHECK(first, 20);
    H icon = CopyIcon(first);
    CHECK(icon && icon != first && DestroyIcon(first), 21);
    for (U mode = 1; mode <= 3; mode++)
        render(icon, 0, 0, 0, 0, 0, mode);
    icon = roundtrip(icon);
    render(icon, 0, 0, 4, 2, 0, 3);
    H brush = CreateSolidBrush(0x2154ef);
    CHECK(brush, 22);
    render(icon, 0, 0, 0, 0, brush, 3);
    CHECK(DeleteObject(brush), 23);
    render(icon, -2, 1, 4, 2, 0, 3);
    render(icon, -3, -1, 8, 4, 0, 3);
    render(icon, -14, -15, 0, 0, 0, 11);
    clear(&dst, 0x235688);
    note(!!DrawIcon(D, -14, -15, icon));
    dump(&dst);
    CHECK(DestroyIcon(icon), 24);
    finish();
}
