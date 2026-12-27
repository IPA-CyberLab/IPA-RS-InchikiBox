// Header and file icon built solely from the guest's fill and text commands.
static U win_color(U c) {
    return (c >> 16) | (c & 0xff00) | (c & 255) << 16;
}
static void box(H dc, int x, int y, int w, int h, U color) {
    H brush = CreateSolidBrush(win_color(color));
    Rect rect = {x, y, x + w, y + h};
    CHECK(brush && FillRect(dc, &rect, brush) && DeleteObject(brush), 32);
}
static void label(H dc, int x, int y, const W *s, U color) {
    int n = 0;
    while (s[n])
        ++n;
    CHECK(SetTextColor(dc, win_color(color)) != ~0u && TextOutW(dc, x, y, s, n), 33);
}
static void paint(H window) {
    enum { Paper = 0xf4f7f9, White = 0xffffff, Rule = 0xc7d2dc };
    Paint p;
    H dc = BeginPaint(window, &p);
    CHECK(dc && SetBkMode(dc, 1), 31);
    box(dc, 0, 0, 472, 344, Paper);
    box(dc, 0, 0, 472, 54, Dark);
    box(dc, 19, 15, 29, 24, Tint);
    box(dc, 31, 15, 17, 4, Dark);
    box(dc, 22, 22, 23, 13, Dark);
    box(dc, 20, 25, 30, 14, Tint);
    label(dc, 63, 19, L"仕分け箱", White);
    label(dc, 150, 19, TRAY, Tint);
    label(dc, 392, 19, ARCH, White);
    box(dc, 19, 93, 238, 170, Rule);
    box(dc, 278, 70, 4, 17, Dark);
    label(dc, 290, 70, L"プレビュー", Dark);
    box(dc, 278, 94, 174, 1, Rule);
    box(dc, 278, 148, 174, 1, Rule);
    label(dc, 279, 162, L"担当", Dark);
    label(dc, 279, 218, L"内容", Dark);
    box(dc, 20, 274, 432, 1, Rule);
    CHECK(EndPaint(window, &p), 34);
}
