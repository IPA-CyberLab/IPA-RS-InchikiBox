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
