// Inspect only the explicitly supplied self-authored data file. Nothing
// is loaded as a module. Draw into a private, top-down memory bitmap.
#include "../iconmono/api.h"
API U ExtractIconExW(const W *, int, H *, H *, U);
API U ExtractIconExA(const char *, int, H *, H *, U);
API W *GetCommandLineW(void);
API W **CommandLineToArgvW(const W *, int *);
API H LocalFree(H);
static char line[1024];
static void report(void) {
    unsigned n = 0;
    for (unsigned i = 0; i < used; ++i) {
        if (i)
            line[n++] = ',';
        char rev[10];
        unsigned at = 0, x = observations[i];
        do {
            rev[at++] = '0' + x % 10;
            x /= 10;
        } while (x);
        CHECK(n + at <= sizeof line, 91);
        while (at)
            line[n++] = rev[--at];
    }
    U sent;
    CHECK(WriteFile(GetStdHandle(-11), line, n, &sent, 0) && sent == n, 92);
}
static void inspect(H h) {
    IconInfo info;
    Description bm;
    CHECK(h && GetIconInfo(h, &info) && info.icon && info.color && info.mask, 20);
    CHECK(GetObjectW(info.color, sizeof bm, &bm) == 32, 21);
    note(bm.width);
    note(bm.height);
    note(info.x);
    note(info.y);
    CHECK(DeleteObject(info.mask) && DeleteObject(info.color), 22);
    clear(&dst, 0x00112233);
    CHECK(DrawIconEx(dst.dc, 0, 0, h, 32, 32, 0, 0, 3), 23);
    flush();
    note(get(&dst, 1, 1) & 0xffffff);
    note(get(&dst, 4, 14) & 0xffffff);
    note(get(&dst, 12, 12) & 0xffffff);
    note(get(&dst, 26, 26) & 0xffffff);
    CHECK(DestroyIcon(h), 24);
}
void start(void) {
    int count = 0;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 2, 1);
    const W *file = argv[1];
    char narrow[260];
    for (U i = 0;; ++i) {
        CHECK(i < sizeof narrow && file[i] < 128, 2);
        narrow[i] = file[i];
        if (!file[i])
            break;
    }
    init(&dst, 32, -32, 32);
    note(ExtractIconExW(file, -1, 0, 0, 0));
    note(ExtractIconExA(narrow, -1, 0, 0, 0));
    H large[2] = {0}, small[2] = {0};
    note(ExtractIconExW(file, 0, large, small, 2));
    note(!!large[0]);
    note(!!small[0]);
    note(!large[1] && !small[1]);
    if (large[0])
        inspect(large[0]);
    if (small[0])
        inspect(small[0]);
    large[0] = small[0] = 0;
    note(ExtractIconExA(narrow, 0, large, 0, 1));
    if (large[0])
        inspect(large[0]);
    note(ExtractIconExW(file, -17, 0, small, 1));
    if (small[0])
        inspect(small[0]);
    large[0] = 0;
    note(ExtractIconExW(file, 1, large, 0, 1));
    note(!large[0]);
    if (large[0])
        CHECK(DestroyIcon(large[0]), 25);
    close_dc(&dst);
    CHECK(!LocalFree(argv), 26);
    report();
    ExitProcess(0);
}
