// Repeated glyphs eliminate proportional width as a confounder when
// measuring the space at a soft line break. No font export required.
#include "../txbase/api.h"
static void measured(const W *s, int width, int height, U flags) {
    int unit = extent(L"X");
    Rect r = {3, 7, 3 + width, 7 + height};
    W buffer[24];
    for (int i = 0; i <= length(s); i++)
        buffer[i] = s[i];
    Params p = {sizeof p, 0, 0, 0, 0x7331};
    int size = DrawTextExW(D, buffer, -1, &r, flags, &p);
    note(size / metrics.height);
    note(size % metrics.height);
    note(p.used);
    note((r.bottom - 7) / metrics.height);
    note(r.right - 3 == unit * 3);
    note(r.right - 3 == unit * 3 + extent(L" "));
    note(r.right - 3 == width);
    note(r.right - 3 > unit * 3);
}
void start(void) {
    prepare();
    int dx = extent(L"XXX"), dy = metrics.height;
    measured(L"XXX XXX", dx + 1, 2 * dy, Wrap | Measure);
    measured(L"XXX XXX", dx, 2 * dy, Wrap | Measure);
    measured(L"XXX XXX", dx - 1, 2 * dy, Wrap | Measure);
    measured(L"XXX XXX", dx + extent(L" "), 2 * dy, Wrap | Measure);
    measured(L"XXX\nXXX", dx, 2 * dy, Wrap | Measure);
    measured(L"XXX\n", dx + 1, 2 * dy, Measure);
    measured(L"XXX\nXXX", dx + 1, dy - 1, 0);
    measured(L"XXX\nXXX", dx + 1, dy, 0);
    measured(L"XXX\nXXX", dx + 1, dy + 1, 0);
    measured(L"XXX\nXXX", dx + 1, dy, Partial);
    measured(L"XXX\nXXX", dx + 1, dy + 1, Partial);
    finish();
}
