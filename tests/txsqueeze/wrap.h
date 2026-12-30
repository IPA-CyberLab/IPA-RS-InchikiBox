// Measure relative to this DC's own word and space advances. No glyphs,
// font files or screen captures cross the reference boundary.
#include "../txbase/api.h"
static void probe(const W *input, int extra, int pixels) {
    W s[32];
    int n = length(input);
    CHECK(n < 32, 31);
    for (int i = 0; i <= n; i++)
        s[i] = input[i];
    int word = extent(L"XX"), gap = extent(L" ");
    int width = word + extra * gap + pixels;
    CHECK(width > 0 && gap > 1, 32);
    Rect r = {7, 9, 7 + width, 9 + metrics.height * 8};
    Params p = {sizeof p, 0, 0, 0, 0x55555555};
    int ret = DrawTextExW(D, s, -1, &r, Measure | Wrap, &p);
    note(ret / metrics.height);
    note(r.bottom == ret + 9 && r.x == 7 && r.y == 9);
    note(p.used);
    int drawn = r.right - r.x;
    for (int i = 0; i < 4; i++)
        note(drawn == word + i * gap);
    note(drawn == extent(input));
    note(drawn == width);
    note(drawn > width);
}
