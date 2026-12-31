// Crop a private 1x5 DIB. Each column is encoded as eight decimal
// digits, top to bottom, with zeros for untouched pixels.
#include "../dibrows/abi.h"
API Q SelectObject(Q, Q);
API int GdiFlush(void);
API int SetStretchBltMode(Q, int);
API int StretchDIBits(Q, int, int, int, int, int, int, int, int, const void *, const Info *, D, D);
API int SetDIBitsToDevice(Q, int, int, D, D, int, int, D, D, const void *, const Info *, D);
static const D input[5] = {1, 2, 3, 4, 5};
static void report(D result, D *out) {
    CHECK(GdiFlush(), 2);
    D digits = 0;
    for (D i = 0; i < 8; ++i) {
        CHECK((out[i] & 255) <= 5, 3);
        digits = digits * 10 + (out[i] & 255);
        out[i] = 0;
    }
    if (pos)
        append("/");
    number(result);
    append(",");
    number(digits);
}
static void test(Q dc, D *out, int sign) {
    Info info = format(1, sign * 5, 32);
    for (D y = 0; y < 3; ++y) {
        report(StretchDIBits(dc, 0, 0, 1, 6, 0, y, 1, 3, input, &info, 0, 0xcc0020), out);
        report(StretchDIBits(dc, 0, 0, 1, 3, 0, y, 1, 3, input, &info, 0, 0xcc0020), out);
        report(SetDIBitsToDevice(dc, 0, 0, 1, 3, 0, y, 0, 5, input, &info, 0), out);
    }
    report(SetDIBitsToDevice(dc, 0, 0, 1, 5, 0, 0, 1, 2, input + 1, &info, 0), out);
    report(SetDIBitsToDevice(dc, 0, 0, 1, 3, 0, 2, 1, 2, input + 1, &info, 0), out);
    report(SetDIBitsToDevice(dc, 0, 0, 1, 3, 0, 0, 1, 2, input + 1, &info, 0), out);
}
void start(void) {
    Q dc = CreateCompatibleDC(0);
    Info layout = format(1, -8, 32);
    void *data;
    Q image = CreateDIBSection(dc, &layout, 0, &data, 0, 0);
    CHECK(dc && image && data, 1);
    Q stock = SelectObject(dc, image);
    CHECK(stock && SetStretchBltMode(dc, 3), 4);
    for (D i = 0; i < 8; ++i)
        ((D *)data)[i] = 0;
    test(dc, data, 1);
    test(dc, data, -1);
    CHECK(SelectObject(dc, stock) == image && DeleteObject(image) && DeleteDC(dc), 5);
    finish(0);
}
