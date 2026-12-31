// Compare both arrays with a single-size request and with an image pair.
// The same single-group PE is used for each call. Only return an icon's
// dimensions, center and colors when it is a distinct, valid icon.
#include "../iconextract/probe.h"
static void batch(const W *file, U sides, U n) {
    H large[2] = {0}, small[2] = {0};
    note(ExtractIconExW(file, 0, sides & 1 ? large : 0, sides & 2 ? small : 0, n));
    H handles[4] = {large[0], small[0], large[1], small[1]};
    for (U i = 0; i < 2 * n; ++i) {
        if (!(sides & (1u << (i & 1))))
            continue;
        H h = handles[i];
        if (!h) {
            note(0);
            continue;
        }
        U j = 0;
        while (j < i && handles[j] != h)
            ++j;
        if (j < i) {
            note(2 + j);
            continue;
        }
        IconInfo info;
        if (!GetIconInfo(h, &info)) {
            note(6);
            continue;
        }
        CHECK(info.icon && info.mask && info.color && DeleteObject(info.mask) &&
                  DeleteObject(info.color),
              7);
        note(1);
        inspect(h);
    }
}
void start(void) {
    int count = 0;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 2, 1);
    init(&dst, 32, -32, 32);
    batch(argv[1], 3, 1);
    batch(argv[1], 1, 2);
    batch(argv[1], 2, 2);
    batch(argv[1], 3, 2);
    close_dc(&dst);
    CHECK(!LocalFree(argv), 8);
    report();
    ExitProcess(0);
}
