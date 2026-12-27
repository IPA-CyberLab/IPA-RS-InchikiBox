// GDI accepts COLORREF. Define colours in ordinary RGB order here.
typedef struct {
    U ink, paper, tab;
} Palette;
static const Palette palette[Sheets] = {{0x573b14, 0xfff6ce, 0xf7ce68},
                                        {0x164c49, 0xe0f7ed, 0x86d8c9},
                                        {0x473369, 0xf1eaff, 0xc9adfb},
                                        {0x793832, 0xffe9e0, 0xf7aa95}};
static U color(U rgb) {
    return (rgb >> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
}
static void fill(H dc, Rect r, U rgb) {
    H brush = CreateSolidBrush(color(rgb));
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 49);
}
static void text(H dc, int x, int y, const W *s, U rgb) {
    CHECK(SetTextColor(dc, color(rgb)) != ~0u && TextOutW(dc, x, y, s, length(s)), 50);
}
static void paint(H h) {
    Paint area;
    H dc = BeginPaint(h, &area);
    const Palette *p = palette + index;
    CHECK(dc && SetBkMode(dc, 1), 51);
    fill(dc, (Rect){0, 0, SheetWidth, SheetHeight}, active ? p->ink : p->tab);
    fill(dc, (Rect){3, 3, 233, 325}, p->paper);
    fill(dc, (Rect){3, 3, 233, 58}, p->tab);
    fill(dc, (Rect){17, 15, 47, 45}, p->ink);
    W serial[] = L"１";
    serial[0] += index;
    text(dc, 24, 22, serial, 0xffffff);
    text(dc, 59, 22, topics[index], p->ink);
    text(dc, 163, 22, ARCH, p->ink);
    for (U i = 0; i < Rows; i++) {
        int y = 73 + 42 * i;
        fill(dc, (Rect){16, y, 220, y + 32}, active && i == row ? p->ink : p->tab);
    }
    fill(dc, (Rect){16, 247, 77, 279}, marked ? 0xa43426 : p->tab);
    text(dc, 30, 255, L"重要", marked ? 0xffffff : p->ink);
    fill(dc, (Rect){85, 247, 154, 279}, p->tab);
    text(dc, 95, 255, stacked ? L"並べる" : L"重ねる", p->ink);
    fill(dc, (Rect){162, 247, 220, 279}, p->ink);
    text(dc, 175, 255, L"保存", 0xffffff);
    text(dc, 18, 294, status, p->ink);
    for (U i = 0; i < Sheets; i++) {
        int x = 160 + 16 * i;
        fill(dc, (Rect){x, 297, x + 11, 307}, i == index ? p->ink : p->tab);
    }
    CHECK(EndPaint(h, &area), 52);
}
