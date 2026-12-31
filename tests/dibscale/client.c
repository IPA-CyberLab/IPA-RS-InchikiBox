// Read back only our own zeroed DIB, with clipping, crops, partial rows
// and a twofold enlargement. Compare return values as well as samples.
#include "../dibrows/abi.h"
API Q SelectObject(Q, Q);
API int GdiFlush(void);
API int SetStretchBltMode(Q, int);
API int StretchDIBits(Q, int, int, int, int, int, int, int, int, const void *, const Info *, D, D);
API int SetDIBitsToDevice(Q, int, int, D, D, int, int, D, D, const void *, const Info *, D);
enum { Copy = 0x00cc0020 };
static B input[80];
static void field(D n) {
    if (pos && out[pos - 1] != '/')
        append(",");
    number(n);
}
static void reset(D *dst) {
    for (unsigned i = 0; i < 80; ++i)
        dst[i] = 0;
}
static void report(D *dst, D x, D y) {
    CHECK(GdiFlush(), 4);
    field(dst[0] & 255);
    field(dst[10 * y] & 255);
    field(dst[10 * y + x] & 255);
    field(dst[10 * y + x] >> 24);
}
static void test(Q dc, D *dst, int top, D unit) {
    Info info = format(5, top ? -4 : 4, unit * 8);
    unsigned stride = unit == 4 ? 20 : 16;
    for (D y = 0; y < 4; ++y)
        for (D x = 0; x < 5; ++x) {
            B *p = input + y * stride + x * unit;
            p[0] = y * 5 + x + 1;
            p[1] = 144;
            p[2] = 72;
            if (unit == 4)
                p[3] = 60;
        }
    if (pos)
        append("/");
    reset(dst);
    field(StretchDIBits(dc, 0, 0, 10, 8, 0, 0, 5, 4, input, &info, 0, Copy));
    report(dst, 9, 7);
    reset(dst);
    field(StretchDIBits(dc, -1, 0, 6, 4, 1, 0, 3, 2, input, &info, 0, Copy));
    report(dst, 4, 3);
    reset(dst);
    field(SetDIBitsToDevice(dc, 0, 0, 5, 4, 0, 0, 0, 4, input, &info, 0));
    report(dst, 4, 3);
    reset(dst);
    field(SetDIBitsToDevice(dc, 0, 0, 5, 4, 0, 0, 1, 1, input + stride, &info, 0));
    CHECK(GdiFlush(), 5);
    for (D y = 0; y < 4; ++y)
        field(dst[10 * y] & 255);
    reset(dst);
    field(SetDIBitsToDevice(dc, 0, 0, 3, 2, 1, 0, 0, 4, input, &info, 0));
    report(dst, 2, 1);
}
void start(void) {
    Q dc = CreateCompatibleDC(0);
    Info layout = format(10, -8, 32);
    void *bits;
    Q image = CreateDIBSection(dc, &layout, 0, &bits, 0, 0);
    CHECK(dc && image && bits, 1);
    Q stock = SelectObject(dc, image);
    CHECK(stock && SetStretchBltMode(dc, 3), 2);
    for (D unit = 3; unit <= 4; ++unit)
        for (D top = 0; top < 2; ++top)
            test(dc, bits, top, unit);
    CHECK(SelectObject(dc, stock) == image && DeleteObject(image) && DeleteDC(dc), 3);
    finish(0);
}
