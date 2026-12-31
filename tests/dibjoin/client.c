// Measure contact between the end of a source rectangle and the first
// supplied scan line. Use a padded 24-bit row and an unpadded 32-bit row.
#include "../dibrows/abi.h"
API Q SelectObject(Q, Q);
API int GdiFlush(void);
API int SetDIBitsToDevice(Q, int, int, D, D, int, int, D, D, const void *, const Info *, D);
static const D sample[] = {1, 2, 3, 4, 5, 6, 7, 8};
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
    const D y[] = {0, 1, 3};
    for (int h = 8; h >= -8; h -= 16)
        for (D depth = 24; depth <= 32; depth += 8) {
            Info fmt = format(1, h, depth);
            for (D i = 0; i < 3; ++i)
                for (D row = y[i] + 1; row <= y[i] + 3; ++row)
                    for (D n = 1; n <= 2; n++)
                        transfer(dc, &fmt, y[i], row, n);
        }
    CHECK(SelectObject(dc, stock) == bitmap && DeleteObject(bitmap) && DeleteDC(dc), 4);
    finish(0);
}
