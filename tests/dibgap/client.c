// An isolated scanline can precede, follow or intersect the requested
// source interval. The number returned need not be the painted area.
#include "../dibrows/abi.h"
API Q SelectObject(Q, Q);
API int GdiFlush(void);
API int SetDIBitsToDevice(Q, int, int, D, D, int, int, D, D, const void *, const Info *, D);
static const D sample[] = {1, 2, 3, 4, 5, 6};
static D *image;
static void transfer(Q dc, const Info *fmt, D y, D start, D count) {
    D result = SetDIBitsToDevice(dc, 0, 0, 1, 2, 0, y, start, count, sample + start, fmt, 0);
    CHECK(GdiFlush() && !(image[2] | image[3]), 3);
    if (pos)
        append("/");
    number(result);
    append(",");
    number((image[0] & 255) * 10 + (image[1] & 255));
    image[0] = image[1] = 0;
}
void start(void) {
    Q dc = CreateCompatibleDC(0);
    Info layout = format(1, -4, 32);
    void *data;
    Q bitmap = CreateDIBSection(dc, &layout, 0, &data, 0, 0);
    CHECK(dc && bitmap && data, 1);
    image = data;
    for (D i = 0; i < 4; ++i)
        image[i] = 0;
    Q stock = SelectObject(dc, bitmap);
    CHECK(stock, 2);
    for (int h = 6; h >= -6; h -= 12) {
        Info fmt = format(1, h, 32);
        for (D y = 0; y <= 4; y += 2) {
            for (D row = 0; row < 6; ++row)
                transfer(dc, &fmt, y, row, 1);
            transfer(dc, &fmt, y, 0, 3);
            transfer(dc, &fmt, y, 3, 3);
        }
    }
    CHECK(SelectObject(dc, stock) == bitmap && DeleteObject(bitmap) && DeleteDC(dc), 4);
    finish(0);
}
