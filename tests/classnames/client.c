#include "../classes/api.h"
static void lookup(H h, int length, int real) {
    W buf[15];
    for (U i = 0; i < COUNT(buf); i++)
        buf[i] = 0x5555;
    OBS(real ? RealGetWindowClassW(h, buf, length) : (U)GetClassNameW(h, buf, length));
    for (U i = 0; i < 12; i += 2)
        note((U)buf[i] + ((U)buf[i + 1] << 16));
}
void start(void) {
    const W *name = L"Inchiki和";
    setup(name, basic, 0, 0);
    H h = make(L"INCHIKI和");
    CHECK(h, 2);
    OBS(!!IsWindowUnicode(h));
    for (int real = 0; real <= 1; real++) {
        lookup(h, 15, real);
        lookup(h, 8, real);
        lookup(h, 3, real);
        lookup(h, 1, real);
        lookup(h, 0, real);
    }
    note(FindWindowW(name, 0) == h);
    note(FindWindowW(L"inchiki和", 0) == h);
    CHECK(DestroyWindow(h), 3);
    OBS(!!IsWindowUnicode(h));
    lookup(h, 10, 0);
    done();
}
