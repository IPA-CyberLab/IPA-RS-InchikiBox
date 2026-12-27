enum {
    Snow = 0xf7f8f5,
    White = 0xffffff,
    Black = 0x243850,
    Grey = 0x546579,
    Border = 0xd6dedf,
    Coral = 0xbf4326
};
typedef struct {
    U header, accent, selection;
} Palette;
static const Palette colors[Columns] = {{0x1c4169, 0x88d4ff, 0xe2f0ff},
                                        {0x7b451e, 0xffcc7e, 0xffedd1},
                                        {0x553e75, 0xdcc0ff, 0xf1eaff},
                                        {0x135954, 0x8de5c5, 0xdbf5eb}};
static U color(U rgb) {
    return (rgb >> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
}
static void fill(H dc, int x, int y, int width, int height, U rgb) {
    Rect r = {x, y, x + width, y + height};
    H brush = CreateSolidBrush(color(rgb));
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 55);
}
static void label(H dc, int x, int y, const W *s, U rgb) {
    if (*s)
        CHECK(SetTextColor(dc, color(rgb)) != ~0u && TextOutW(dc, x, y, s, length(s)), 56);
}
static void button(H dc, int x, int y, int w, const W *s, U color, U background) {
    fill(dc, x, y, w, 28, background);
    label(dc, x + (w - (int)length(s) * 16) / 2, y + 6, s, color);
}
static void paint_card(H dc, const Card *c, int y, const Palette *p) {
    int active = c->id == chosen;
    fill(dc, 12, y, 212, 35, active ? p->header : Border);
    fill(dc, 13, y + 1, 210, 33, active ? p->selection : White);
    if (active)
        fill(dc, 13, y + 1, 4, 33, p->header);
    W serial[] = L"00";
    serial[0] += c->id / 10 % 10;
    serial[1] += c->id % 10;
    label(dc, 23, y + 10, serial, Grey);
    label(dc, 49, y + 10, c->text, Black);
    if (c->priority) {
        fill(dc, 192, y + 7, 22, 21, Coral);
        label(dc, 195, y + 10, L"急", White);
    }
}
static void paint(H h) {
    Paint area;
    H dc = BeginPaint(h, &area);
    const Palette *p = colors + lane;
    const Column *column = &board.column[lane];
    CHECK(dc && SetBkMode(dc, 1), 57);
    fill(dc, 0, 0, 236, 344, Snow);
    fill(dc, 0, 0, 236, 50, p->header);
    // Four bars show the current step, even in monochrome.
    for (U i = 0; i < Columns; i++) {
        fill(dc, 14 + i * 7, 17, 5, 17, i <= lane ? p->accent : p->header);
        if (i > lane)
            fill(dc, 14 + i * 7, 30, 5, 4, p->accent);
    }
    label(dc, 52, 17, titles[lane], White);
    W count[] = L"０件";
    count[0] += column->count;
    label(dc, 101, 17, count, p->accent);
    label(dc, 172, 17, ARCH, White);
    for (U i = 0; i < column->count; i++)
        paint_card(dc, column->cards + i, 62 + 41 * i, p);
    if (!column->count) {
        fill(dc, 83, 105, 70, 46, Border);
        fill(dc, 86, 108, 64, 40, Snow);
        fill(dc, 106, 126, 24, 3, p->header);
        fill(dc, 116, 116, 4, 24, p->header);
        label(dc, 54, 164, L"項目はありません", Grey);
    }
    fill(dc, 12, 229, 153, 32, Border);
    button(dc, 171, 231, 53, L"追加", White, p->header);
    const U disabled = 0x9ba7ae;
    button(dc, 12, 270, 49, L"戻す", lane ? Black : disabled, 0xe7ebeb);
    button(dc, 66, 270, 49, L"送る", lane + 1 < Columns ? White : disabled,
           lane + 1 < Columns ? p->header : 0xe7ebeb);
    button(dc, 120, 270, 49, L"急ぎ", Coral, 0xffe9dc);
    button(dc, 174, 270, 50, confirmation ? L"確定" : L"削除", confirmation ? White : Grey,
           confirmation ? Coral : 0xe7ebeb);
    fill(dc, 0, 308, 236, 36, p->selection);
    label(dc, 12, 318, tip, confirmation ? Coral : p->header);
    button(dc, 171, 312, 53, kana ? L"かな" : L"英字", kana ? White : p->header,
           kana ? p->header : White);
    CHECK(EndPaint(h, &area), 58);
}
static void redraw(void) {
    CHECK(InvalidateRect(window, 0, 0) && UpdateWindow(window), 59);
}
