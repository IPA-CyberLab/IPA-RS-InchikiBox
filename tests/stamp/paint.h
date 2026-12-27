static U color(U c) {
    return (c >> 16) | (c & 0xff00) | ((c & 255) << 16);
}
static void fill(H dc, int x, int y, int w, int h, U raw) {
    H brush = CreateSolidBrush(color(raw));
    Rect r = {x, y, x + w, y + h};
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 30);
}
static void text(H dc, int x, int y, const W *s, U raw) {
    U n = 0;
    while (s[n])
        n++;
    if (n)
        CHECK(SetTextColor(dc, color(raw)) != ~0u && TextOutW(dc, x, y, s, n), 31);
}
static Vertex point(int x, int y, U raw) {
    return (Vertex){x, y, (W)((raw >> 16) << 8), (W)(raw & 0xff00), (W)(raw << 8), 0};
}
static void shade(H dc, int x, int y, int w, int h, U a, U b, U vertical) {
    Vertex v[] = {point(x, y, a), point(x + w, y + h, b)};
    U index[] = {0, 1};
    CHECK(GradientFill(dc, v, 2, index, 1, vertical), 32);
}
static void button(H dc, int x, int width, const W *s, int chars, int on) {
    fill(dc, x, 300, width, 30, on ? Ink : 0xe2e5e4);
    text(dc, x + (width - 16 * chars) / 2, 307, s, on ? 0xffffff : 0x67757a);
}
static void paint(H h) {
    Paint p;
    H dc = BeginPaint(h, &p);
    CHECK(dc, 33);
    if (live) {
        CHECK(SetBkMode(dc, 1) && SetStretchBltMode(dc, 3), 34);
        fill(dc, 0, 0, 464, 344, 0xf5f4ee);
        shade(dc, 0, 0, 464, 46, Ink, 0x365c65, 0);
        fill(dc, 20, 12, 10, 10, 0xf8ad86);
        fill(dc, 32, 12, 10, 10, Accent);
        fill(dc, 20, 24, 10, 10, 0xf5c65c);
        fill(dc, 32, 24, 10, 10, 0xffffff);
        text(dc, 56, 15, L"絵工房", 0xffffff);
        text(dc, 126, 15, HERE, Accent);
        text(dc, 315, 15, L"16 x 12", 0xd1dfdd);
        text(dc, 403, 15, ARCH, 0xffffff);

        fill(dc, Left - 2, Top - 2, Columns * Cell + 4, Rows * Cell + 4, Ink);
        CHECK(StretchBlt(dc, Left, Top, Columns * Cell, Rows * Cell, page.dc, 0, 0, Columns, Rows,
                         SourceCopy),
              35);
        for (int x = 1; x < Columns; x++)
            fill(dc, Left + x * Cell - 1, Top, 1, Rows * Cell, 0xdde2df);
        for (int y = 1; y < Rows; y++)
            fill(dc, Left, Top + y * Cell - 1, Columns * Cell, 1, 0xdde2df);
        for (U i = 0; i < Colors; i++) {
            int x = Left + i * 32;
            fill(dc, x, 266, 30, 24, i == selected ? Ink : 0xe2e5e4);
            fill(dc, x + 2, 268, 26, 20, palette[i]);
            if (i == selected)
                fill(dc, x + 8, 292, 14, 2, Ink);
        }
        text(dc, 304, 60, L"仕上がり", Ink);
        shade(dc, 304, 82, 144, 108, 0xe3ede9, 0xf6d4af, 1);
        CHECK(TransparentBlt(dc, 304, 82, 144, 108, page.dc, 0, 0, Columns, Rows, color(Paper)),
              36);
        text(dc, 304, 200, OTHER, Ink);
        fill(dc, 304, 221, 80, 60, 0xe1e3de);
        Blend opacity = {0, 0, available ? 255 : 44, 0};
        CHECK(AlphaBlend(dc, 304, 221, 80, 60, available ? mail.dc : page.dc, 0, 0, Columns, Rows,
                         opacity),
              37);
        text(dc, 396, 243, available ? L"受信" : L"待機", available ? Ink : 0x6e7979);
        button(dc, 20, 76, L"戻す", 2, can_undo);
        button(dc, 108, 76, L"保存", 2, 1);
        button(dc, 196, 80, L"送信", 2, 1);
        button(dc, 304, 144, L"取り込む", 4, available);
        if (status) {
            // Keep the status clear of the preview and the controls.
            fill(dc, 190, 9, 119, 28, Ink);
            text(dc, 197, 15, status, 0xffffff);
        }
    }
    CHECK(EndPaint(h, &p), 38);
}
