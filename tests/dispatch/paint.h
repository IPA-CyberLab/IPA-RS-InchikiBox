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
    fill(dc, 0, 0, 464, 344, Paper);
    fill(dc, 0, 0, 464, 48, Ink);
    fill(dc, 20, 13, 20, 16, Accent);
    fill(dc, 42, 18, 7, 11, Accent);
    fill(dc, 49, 23, 4, 6, Accent);
    fill(dc, 24, 30, 5, 4, White);
    fill(dc, 43, 30, 5, 4, White);
    label(dc, 68, 16, L"配送手配", White);
    label(dc, 151, 16, HERE, Accent);
    label(dc, 378, 16, ARCH, White);
    label(dc, 20, 60, L"お届け先", Ink);
    label(dc, 240, 60, L"配送サービス", Ink);
    fill(dc, 20, 125, 424, 1, Rule);
    fill(dc, 20, 137, 4, 16, Ink);
    label(dc, 34, 137, L"送料の試算", Ink);
    label(dc, 423, 137, L"円", Ink);
    fill(dc, 20, 164, 424, 1, Rule);
    label(dc, 20, 188, L"梱包サイズ", Ink);
    label(dc, 240, 188, L"配達時間帯", Ink);
    fill(dc, 20, 291, 424, 1, Rule);
    label(dc, 20, 305, OTHER L"から", Ink);
    CHECK(EndPaint(h, &p), 36);
}
