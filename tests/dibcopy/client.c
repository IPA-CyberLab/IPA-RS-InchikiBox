// Independently pack each orientation, leave non-zero padding in the
// input and check a sentinel on each side of the destination rows.
#include "../dibrows/abi.h"
API Q SelectObject(Q, Q);
API D GetLastError(void);
static B band[88];
static void clear(void) {
    for (unsigned i = 0; i < sizeof band; ++i)
        band[i] = 0xa5;
}
static D pitch(D width, D unit) {
    D bytes = width * unit;
    while (bytes & 3)
        ++bytes;
    return bytes;
}
static B sample(D x, D y, D c) {
    return (B)(19 + 7 * x + 11 * y + 39 * c);
}
static void source(D width, D step, int top) {
    clear();
    for (D j = 0; j < 4; ++j)
        for (D i = 0; i < width * step; ++i)
            band[4 + j * pitch(width, step) + i] = sample(i / step, top ? j : 3 - j, i % step);
}
static void expect(const B *data, D width, D step, int top, D alpha, B pad) {
    D row = pitch(width, step);
    for (D j = 0; j < 4; ++j) {
        for (D i = 0; i < row; ++i) {
            D c = i % step;
            B wanted = i >= width * step  ? pad
                       : c == 3 && !alpha ? 0
                                          : sample(i / step, top ? j : 3 - j, c);
            CHECK(data[j * row + i] == wanted, 10);
        }
    }
}
static D cases;
static void convert(Q dc, D width, D form, int direction) {
    Info layout = format(width, direction ? -4 : 4, form * 8);
    void *ptr = 0;
    Q image = CreateDIBSection(dc, &layout, 0, &ptr, 0, 0);
    CHECK(image && ptr, 1);
    for (D input = 3; input <= 4; ++input) {
        for (int top = 0; top < 2; ++top) {
            Info set = format(width, top ? -4 : 4, input * 8);
            source(width, input, top);
            CHECK(SetDIBits(0, image, 0, 4, band + 4, &set, 0) == 4 && !set.bytes, 2);
            expect(ptr, width, form, direction, input == 4, 0);
            for (D output = 3; output <= 4; ++output) {
                for (int reverse = 0; reverse < 2; ++reverse) {
                    Info get = format(width, reverse ? -4 : 4, output * 8);
                    clear();
                    CHECK(GetDIBits(dc, image, 0, 4, band + 4, &get, 0) == 4, 3);
                    CHECK(get.bytes == pitch(width, output) * 4, 4);
                    expect(band + 4, width, output, reverse, input == 4 && form == 4, 0);
                    for (D i = 0; i < sizeof band; ++i)
                        if (i < 4 || i >= 4 + get.bytes)
                            CHECK(band[i] == 0xa5, 5);
                    ++cases;
                }
            }
        }
    }
    CHECK(DeleteObject(image), 6);
}
static void rejected(Q dc) {
    Info info = format(3, -4, 32);
    void *bits;
    Q image = CreateDIBSection(dc, &info, 0, &bits, 0, 0);
    CHECK(image && bits, 11);
    clear();
    CHECK(!GetDIBits(dc, image, 0, 1, bits, &info, 0) && GetLastError() == 87, 12);
    CHECK(!SetDIBits(dc, image, 0, 2, bits, &info, 0) && GetLastError() == 87, 13);
    CHECK(!GetDIBits(dc, image, 4, 1, band, &info, 0) && GetLastError() == 87, 14);
    CHECK(!SetDIBits(dc, image, -1, 1, band, &info, 0) && GetLastError() == 87, 15);
    info.height = (int)0x80000000u;
    CHECK(!SetDIBits(dc, image, 0, 1, band, &info, 0) && GetLastError() == 50, 16);
    info.height = 4;
    info.compression = 1;
    CHECK(!SetDIBits(dc, image, 0, 1, band, &info, 0) && GetLastError() == 50, 17);
    info.compression = 0;
    CHECK(!GetDIBits(dc, image, 0, 1, band, &info, 1) && GetLastError() == 50, 18);
    CHECK(!GetDIBits(dc, image, 0, 1, &info, &info, 0) && GetLastError() == 87, 19);
    Q stock = SelectObject(dc, image);
    CHECK(stock && !GetDIBits(dc, image, 0, 1, band, &info, 0) && GetLastError() == 170, 20);
    CHECK(!SetDIBits(dc, image, 0, 1, band, &info, 0) && GetLastError() == 170, 21);
    CHECK(SelectObject(dc, stock) == image, 22);
    for (D i = 0; i < 48; ++i)
        CHECK(!((B *)bits)[i] && band[i] == 0xa5, 23);
    CHECK(!info.bytes && DeleteObject(image), 24);
    CHECK(!GetDIBits(dc, image, 0, 1, band, &info, 0) && GetLastError() == 6, 25);
}
static void mask(Q dc) {
    B black[] = {0x40, 0xff, 0xa0, 0xff};
    Q image = CreateBitmap(3, 2, 1, 1, black);
    Info info = {.size = 40};
    CHECK(image && GetDIBits(dc, image, 0, 0, 0, &info, 0), 26);
    CHECK(info.bits == 1 && info.width == 3 && info.height == 2 && info.bytes == 8, 27);
    D rgb[6];
    info = format(3, 2, 32);
    CHECK(GetDIBits(dc, image, 0, 2, rgb, &info, 0) == 2, 28);
    for (D i = 0; i < 6; ++i)
        CHECK(rgb[i] == (i % 2 ? 0 : 0xffffff), 29);
    CHECK(DeleteObject(image), 30);
}
void start(void) {
    Q dc = CreateCompatibleDC(0);
    CHECK(dc, 31);
    for (D width = 1; width <= 5; ++width)
        for (D form = 3; form <= 4; ++form)
            for (int direction = 0; direction < 2; ++direction)
                convert(dc, width, form, direction);
    rejected(dc);
    mask(dc);
    CHECK(DeleteDC(dc), 32);
    number(cases);
    finish(0);
}
