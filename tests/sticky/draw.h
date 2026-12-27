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
enum { DetailLeft = SheetWidth + 40 };
static int expanded(const Info *info) {
    return info->inside.right - info->inside.x >= 720 &&
           info->inside.bottom - info->inside.y >= SheetHeight;
}
// Display a wide, lined copy of the four editable rows. Preserve the EDIT
// controls and their selection when the same popup goes back to the desk.
static void details(H dc, const Palette *p, const Info *info) {
    int width = info->inside.right - info->inside.x;
    int height = info->inside.bottom - info->inside.y;
    fill(dc, (Rect){0, 0, width, height}, p->ink);
    fill(dc, (Rect){SheetWidth, 3, width - 3, height - 3}, p->paper);
    fill(dc, (Rect){SheetWidth, 3, width - 3, 58}, p->tab);
    text(dc, DetailLeft, 22, L"内容の確認", p->ink);
    text(dc, width - 266, 22, L"行を選んで左側で編集", p->ink);
    int right = width - 40;
    for (U i = 0; i < Rows; ++i) {
        int y = 73 + 42 * i;
        W line[Letters + 1], digit[] = L"１";
        int n = GetWindowTextW(fields[i], line, Letters + 1);
        CHECK(n >= 0 && n <= Letters, 72);
        line[n] = 0;
        digit[0] += i;
        fill(dc, (Rect){DetailLeft, y, right, y + 32}, 0xffffff);
        fill(dc, (Rect){DetailLeft, y, DetailLeft + 38, y + 32},
             active && i == row ? p->ink : p->tab);
        text(dc, DetailLeft + 11, y + 8, digit, active && i == row ? 0xffffff : p->ink);
        if (n)
            text(dc, DetailLeft + 57, y + 8, line, p->ink);
        fill(dc, (Rect){right - 7, y, right, y + 32}, active && i == row ? p->ink : p->tab);
    }
    fill(dc, (Rect){DetailLeft, 247, right, 279}, p->tab);
    text(dc, DetailLeft + 14, 255, L"Ctrl+D   重要     Ctrl+S   保存", p->ink);
    text(dc, DetailLeft, 294, L"Ctrl+N   すべての付箋を並べる・重ねる", p->ink);
}
static void paint(H h) {
    Paint area;
    H dc = BeginPaint(h, &area);
    const Palette *p = palette + index;
    CHECK(dc && SetBkMode(dc, 1), 51);
    Info info;
    info.length = sizeof info;
    CHECK(GetWindowInfo(h, &info), 73);
    if (live && expanded(&info))
        details(dc, p, &info);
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
