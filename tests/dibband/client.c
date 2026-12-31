// All 15 nonempty intervals of a synthetic five-scan image. Each
// result is a bit mask of the intervals that disagree with bottom-
// relative numbering. The index runs by start and then length.
#include "../dibrows/abi.h"
static void test(Q dc, Q bmp, int top, int depth) {
    D read = 0, write = 0, length = 0, padding = 0, bit = 1;
    D rows[5] = {1, 2, 3, 4, 5}, stripe[5] = {11, 12, 13, 14, 15};
    for (D start = 0; start < 5; ++start) {
        for (D n = 1; start + n <= 5; ++n, bit *= 2) {
            Info normal = format(1, 5, 32), info = format(1, top ? -5 : 5, depth);
            CHECK(SetDIBits(dc, bmp, 0, 5, rows, &normal, 0) == 5, 2);
            D data[7];
            for (D i = 0; i < 7; ++i)
                data[i] = 0xdeadbeef;
            if ((D)GetDIBits(dc, bmp, start, n, data + 1, &info, 0) != n)
                length |= bit;
            for (D i = 0; i < n; ++i)
                if ((data[1 + i] & 255) != rows[start + (top ? n - 1 - i : i)])
                    read |= bit;
            for (D i = 0; i < 7; ++i)
                if ((!i || i > n) && data[i] != 0xdeadbeef)
                    padding |= bit;
            info = format(1, top ? -5 : 5, depth);
            if ((D)SetDIBits(dc, bmp, start, n, stripe, &info, 0) != n)
                length |= bit;
            CHECK(GetDIBits(dc, bmp, 0, 5, data, &normal, 0) == 5, 3);
            for (D i = 0; i < 5; ++i) {
                D expected = rows[i];
                if (i >= start && i < start + n)
                    expected = stripe[top ? n - 1 - (i - start) : i - start];
                if ((data[i] & 255) != expected)
                    write |= bit;
            }
        }
    }
    if (pos)
        append("/");
    number(read);
    append(",");
    number(write);
    append(",");
    number(length);
    append(",");
    number(padding);
}
void start(void) {
    Q dc = CreateCompatibleDC(0), bmp = CreateBitmap(1, 5, 1, 32, 0);
    CHECK(dc && bmp, 1);
    for (int depth = 24; depth <= 32; depth += 8)
        for (int top = 0; top <= 1; ++top)
            test(dc, bmp, top, depth);
    CHECK(DeleteObject(bmp) && DeleteDC(dc), 4);
    finish(0);
}
