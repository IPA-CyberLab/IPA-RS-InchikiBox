// Separate horizontal crop, vertical crop and partial-band effects.
// Read only this PE's own memory surface. For each call record the
// return, first source column and six row numbers (zero if untouched).
#include "../dibrows/abi.h"
API Q SelectObject(Q, Q);
API int GdiFlush(void);
API int SetStretchBltMode(Q, int);
API int StretchDIBits(Q, int, int, int, int, int, int, int, int, const void *, const Info *, D, D);
API int SetDIBitsToDevice(Q, int, int, D, D, int, int, D, D, const void *, const Info *, D);
static D input[24], *image;
static void report(D result) {
    D first = 0, rows = 0;
    CHECK(GdiFlush(), 1);
    for (D i = 0; i < 6; ++i) {
        D c = image[i * 4] & 255;
        if (!first)
            first = c / 10;
        rows = rows * 10 + c % 10;
    }
    for (D i = 0; i < 24; ++i)
        image[i] = 0;
    if (pos)
        append("/");
    number(result);
    append(",");
    number(1000000 * first + rows);
}
static void test(Q dc, int height) {
    Info fmt = format(4, height, 32);
    for (int x = 0; x <= 1; ++x) {
        report(StretchDIBits(dc, 0, 0, 3, 3, x, 0, 3, 3, input, &fmt, 0, 0xcc0020));
        report(StretchDIBits(dc, 0, 0, 3, 3, x, 1, 3, 3, input, &fmt, 0, 0xcc0020));
        report(StretchDIBits(dc, 0, 0, 4, 3, x, 0, 3, 3, input, &fmt, 0, 0xcc0020));
    }
    report(StretchDIBits(dc, 0, -1, 4, 3, 0, 0, 4, 3, input, &fmt, 0, 0xcc0020));
    report(SetDIBitsToDevice(dc, 0, 0, 3, 3, 1, 0, 2, 3, input + 8, &fmt, 0));
    report(SetDIBitsToDevice(dc, 0, 0, 3, 3, 1, 1, 2, 3, input + 8, &fmt, 0));
    report(SetDIBitsToDevice(dc, 0, 0, 3, 3, 1, 3, 2, 3, input + 8, &fmt, 0));
    report(SetDIBitsToDevice(dc, 0, -1, 3, 3, 1, 0, 0, 6, input, &fmt, 0));
    report(SetDIBitsToDevice(dc, 0, 0, 3, 2, 1, 0, 3, 3, input + 12, &fmt, 0));
}
void start(void) {
    Q dc = CreateCompatibleDC(0);
    Info formatOut = format(4, -6, 32);
    void *data;
    Q bitmap = CreateDIBSection(dc, &formatOut, 0, &data, 0, 0);
    CHECK(dc && bitmap && data, 2);
    image = data;
    Q stock = SelectObject(dc, bitmap);
    CHECK(stock && SetStretchBltMode(dc, 3), 3);
    for (D i = 0; i < 24; ++i) {
        image[i] = 0;
        input[i] = 10 * (i % 4 + 1) + i / 4 + 1;
    }
    test(dc, 6);
    test(dc, -6);
    CHECK(SelectObject(dc, stock) == bitmap && DeleteObject(bitmap) && DeleteDC(dc), 4);
    finish(0);
}
