// Ordinary GDI calls from the two guest processes, including the document
// preview. Every character comes from the file, a control or the PE.
enum {
    Paper = 0xfffcf4,
    Ink = 0x18343a,
    Slate = 0x4d6267,
    Rule = 0xd7dbcf,
    Cloud = 0xeaf3f0,
    Sea = 0x00665a,
    Ochre = 0xe0a53e,
    Coral = 0xac4431,
    White = 0xffffff
};
static U color(U c) {
    return (c >> 16) | (c & 0x00ff00) | ((c & 255) << 16);
}
static void tile(H dc, int x, int y, int w, int h, U rgb) {
    Rect r = {x, y, x + w, y + h};
    H b = CreateSolidBrush(color(rgb));
    CHECK(b && FillRect(dc, &r, b) && DeleteObject(b), 41);
}
static void label(H dc, int x, int y, const W *s, U rgb) {
    int n = 0;
    while (s[n])
        ++n;
    CHECK(n && SetTextColor(dc, color(rgb)) != ~0u && TextOutW(dc, x, y, s, n), 42);
}
static void paint(H h) {
    Paint p;
    H dc = BeginPaint(h, &p);
    CHECK(dc && SetBkMode(dc, 1), 43);
    U shade = WRITER ? Sea : Ink;
    tile(dc, 0, 0, Width, Height, Paper);
    tile(dc, 0, 0, Width, 62, shade);
    tile(dc, 0, 0, 7, 62, WRITER ? 0x9ddac2 : Ochre);
    // A sheet of ruled notepaper and a small tab mark the document.
    tile(dc, 28, 16, 23, 30, WRITER ? Paper : Ochre);
    tile(dc, 32, 22, 15, 2, shade);
    tile(dc, 32, 28, 15, 2, shade);
    tile(dc, 32, 34, 10, 2, shade);
    label(dc, 66, 23, WRITER ? L"メモ帳" : L"文書一覧", White);
    label(dc, 325, 23, WRITER ? L"EDITOR  /  02" : L"FOLDER  /  01", 0xd8e6e3);
    tile(dc, 26, 87, 7, 14, Ochre);
    label(dc, 43, 86, L"会議メモ.ibd", Ink);
    tile(dc, 26, 119, 396, 86, WRITER ? Cloud : White);
    tile(dc, 26, 119, 396, 1, Rule);
    tile(dc, 26, 205, 396, 1, Rule);
#if WRITER
    label(dc, 40, 179, L"本文は２１文字まで", Slate);
    label(dc, 26, 257, tip, saved ? Sea : Slate);
    label(dc, 26, 294, L"Ctrl + S   保存", Slate);
    const W *button = L"保存する";
#else
    label(dc, 40, 134, L"保存された内容", Slate);
    label(dc, 40, 169, text, Ink);
    label(dc, 26, 257, tip, saved ? Sea : Slate);
    label(dc, 26, 294, L"Ctrl + O   開く", Slate);
    const W *button = started ? L"編集へ戻る" : L"文書を開く";
#endif
    tile(dc, 26, 229, 396, 1, Rule);
    tile(dc, 282, 248, 140, 42, pressed ? Ink : shade);
    label(dc, WRITER ? 320 : 312, 261 + pressed, button, White);
    CHECK(EndPaint(h, &p), 44);
}
