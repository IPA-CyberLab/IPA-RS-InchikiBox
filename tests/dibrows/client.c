// Compare query output and the order of rows. All input and all
// inspected pixels belong to this process's synthetic 3 by 4 image.
#include "abi.h"
static void field(D n) {
    append(",");
    number(n);
}
static void test(Q dc, D kind) {
    Info source = format(3, kind == 2 ? -4 : 4, 32);
    void *direct = 0;
    Q bmp = kind ? CreateDIBSection(dc, &source, 0, &direct, 0, 0) : CreateBitmap(3, 4, 1, 32, 0);
    CHECK(bmp && (kind == 0 || direct), 1);
    Info query = {.size = 40};
    if (kind)
        append("/");
    number(GetDIBits(dc, bmp, 0, 0, 0, &query, 0));
    field(query.width);
    field(query.height);
    field(query.bits);
    field(query.bytes);
    for (D top = 0; top <= 1; ++top) {
        Info info = format(3, top ? -4 : 4, 32);
        D in[12], dst[12];
        for (D i = 0; i < 12; ++i) {
            in[i] = 0x72020300 + i / 3 + 1;
            dst[i] = 0;
        }
        field(SetDIBits(dc, bmp, 0, 4, in, &info, 0));
        field(GetDIBits(dc, bmp, 1, 2, dst, &info, 0));
        field((dst[0] & 255) * 10 + (dst[3] & 255));
        field(dst[0] >> 24);
        field(info.bytes);
        in[0] = 9;
        field(SetDIBits(dc, bmp, 1, 1, in, &info, 0));
        info = format(3, -4, 24);
        field(GetDIBits(dc, bmp, 0, 4, dst, &info, 0));
        D rows = 0;
        for (D i = 0; i < 4; ++i)
            rows = rows * 10 + (dst[3 * i] & 255);
        field(rows);
        field(info.bytes);
        field(GetDIBits(dc, bmp, 3, 2, dst, &info, 0));
        field(dst[0] & 255);
    }
    CHECK(DeleteObject(bmp), 2);
}
void start(void) {
    Q dc = CreateCompatibleDC(0);
    CHECK(dc, 3);
    for (D kind = 0; kind < 3; ++kind)
        test(dc, kind);
    CHECK(DeleteDC(dc), 4);
    finish(0);
}
