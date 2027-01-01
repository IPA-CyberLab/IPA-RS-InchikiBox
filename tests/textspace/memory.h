#include "api.h"
typedef struct {
    U size;
    int width, height;
    W planes, bits;
    U fields[6];
} Header;
_Static_assert(sizeof(Header) == 40, "BITMAPINFOHEADER layout");
API H CreateDIBSection(H, const Header *, U, void **, H, U);
API U GetPixel(H, int, int);
static inline H memory(H dc, void **data) {
    static const Header h = {40, 96, -72, 1, 32, {0}};
    H image = CreateDIBSection(dc, &h, 0, data, 0, 0);
    CHECK(image && *data, 43);
    return image;
}
