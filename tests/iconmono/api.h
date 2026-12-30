#include "../gdiscale/api.h"
typedef struct {
    int icon;
    U x, y;
    H mask, color;
} IconInfo;
_Static_assert(sizeof(IconInfo) == 32 && __builtin_offsetof(IconInfo, mask) == 16, "ICONINFO");
API H CreateIcon(H, int, int, Byte, Byte, const Byte *, const Byte *);
API H CreateIconIndirect(const IconInfo *);
API H CopyIcon(H);
API int DestroyIcon(H);
API int GetIconInfo(H, IconInfo *);
API int DrawIcon(H, int, int, H);
API int DrawIconEx(H, int, int, H, int, int, U, H, U);
API H CreateBitmap(int, int, U, U, const void *);
API H GetModuleHandleW(const W *);
static inline void bitmap_info(H bm) {
    Description d;
    CHECK(GetObjectW(bm, sizeof d, &d) == 32, 30);
    note(d.width);
    note(d.height);
    note(d.row);
    note(d.planes);
    note(d.bits);
    note(!d.data);
}
static inline H roundtrip(H icon) {
    IconInfo info;
    CHECK(GetIconInfo(icon, &info), 31);
    note(!!info.icon);
    note(info.x);
    note(info.y);
    note(!!info.color);
    bitmap_info(info.mask);
    if (info.color)
        bitmap_info(info.color);
    info.x = 17;
    info.y = 92;
    H second = CreateIconIndirect(&info);
    CHECK(second && second != icon, 32);
    CHECK(DeleteObject(info.mask), 33);
    if (info.color)
        CHECK(DeleteObject(info.color), 34);
    CHECK(DestroyIcon(icon), 35);
    return second;
}
static inline void render(H icon, int x, int y, int w, int h, H brush, U flags) {
    clear(&dst, 0x235688);
    note(!!DrawIconEx(D, x, y, icon, w, h, 0, brush, flags));
    flush();
    for (U j = 0; j < dst.height; j++)
        for (U i = 0; i < dst.w; i++)
            note(get(&dst, i, j) & 0xffffff);
}
