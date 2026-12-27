static U color(U c) {
    return (c >> 16) | (c & 0xff00) | ((c & 255) << 16);
}
static void fill(H dc, int x, int y, int width, int height, U c) {
    H brush = CreateSolidBrush(color(c));
    Rect box = {x, y, x + width, y + height};
    CHECK(brush && FillRect(dc, &box, brush) && DeleteObject(brush), 34);
}
static void label(H dc, int x, int y, const W *s, U c) {
    U n = 0;
    while (s[n])
        n++;
    CHECK(SetTextColor(dc, color(c)) != ~0u && TextOutW(dc, x, y, s, n), 35);
}
static void paint(H h) {
    enum { Paper = 0xf4f7f9, White = 0xffffff, Rule = 0xc5d1db };
    Paint p;
    H dc = BeginPaint(h, &p);
    CHECK(dc && SetBkMode(dc, 1), 33);
    fill(dc, 0, 0, 464, 328, Paper);
    fill(dc, 0, 0, 464, 48, Ink);
    fill(dc, 20, 12, 27, 24, Accent);
    fill(dc, 31, 12, 5, 9, Ink);
    fill(dc, 20, 21, 27, 2, Ink);
    fill(dc, 24, 28, 8, 3, Ink);
    label(dc, 61, 16, L"注文票", White);
    label(dc, 128, 16, HERE, Accent);
    label(dc, 378, 16, ARCH, White);
    fill(dc, 20, 236, 424, 1, Rule);
    fill(dc, 20, 252, 5, 18, Ink);
    label(dc, 36, 253, OTHER L"からの注文", Ink);
    fill(dc, 20, 307, 424, 1, Rule);
    CHECK(EndPaint(h, &p), 36);
}
