static U color(U rgb) {
    return (rgb >> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
}
static void fill(H dc, Rect r, U rgb) {
    H brush = CreateSolidBrush(color(rgb));
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 48);
}
static void label(H dc, int x, int y, const W *s, U rgb) {
    if (*s)
        CHECK(SetTextColor(dc, color(rgb)) != ~0u && TextOutW(dc, x, y, s, length(s)), 49);
}
// Draw a folded envelope and its seal with rectangles so the sample
// uses only its own artwork on both the native and interpreted paths.
static void envelope(H dc, int x, int y, U ink, U paper, int sealed) {
    fill(dc, (Rect){x, y, x + 38, y + 26}, ink);
    fill(dc, (Rect){x + 2, y + 2, x + 36, y + 24}, paper);
    for (int i = 0; i < 12; i++) {
        int a = x + 2 + (i * 3) / 2;
        fill(dc, (Rect){a, y + 3 + i, a + 2, y + 5 + i}, ink);
        fill(dc, (Rect){2 * x + 36 - a, y + 3 + i, 2 * x + 38 - a, y + 5 + i}, ink);
    }
    if (sealed)
        fill(dc, (Rect){x + 15, y + 11, x + 23, y + 19}, 0xdc683f);
}
static void render(H h) {
    Paint paint;
    Rect r;
    H dc = BeginPaint(h, &paint);
    CHECK(dc && SetBkMode(dc, 1) && GetClientRect(h, &r), 50);
    U ink = palette ? 0x73344e : 0x145257, accent = palette ? 0xad4c70 : 0x137769;
    U tint = palette ? 0xffebef : 0xdff5ed;
    fill(dc, r, 0xf9f8f3);
    if (r.right >= 444 && r.bottom >= 244) {
        int edge = r.right - 18;
        fill(dc, (Rect){0, 0, r.right, 46}, tint);
        fill(dc, (Rect){0, 0, 6, 46}, accent);
        envelope(dc, 18, 10, ink, 0xfffefa, star);
        label(dc, 70, 15, self ? L"山  から  海へ" : L"海  から  山へ", ink);
        label(dc, edge - 16 * (int)length(status), 15, status, ink);
        label(dc, 19, 59, L"下書き", ink);
        if (star) {
            fill(dc, (Rect){edge - 53, 55, edge, 78}, 0xa23f35);
            label(dc, edge - 43, 58, L"重要", 0xffffff);
        }
        int y = r.bottom - 115;
        fill(dc, (Rect){18, y, edge, r.bottom - 35}, 0xffffff);
        fill(dc, (Rect){18, y, 22, r.bottom - 35}, received ? accent : 0xb3c4c4);
        label(dc, 34, y + 13, self ? L"海からの手紙" : L"山からの手紙", ink);
        if (received && letter.star)
            label(dc, edge - 54, y + 13, L"重要", 0xa23f35);
        if (received)
            label(dc, 34, y + 43, letter.text, 0x223d48);
        else
            label(dc, 34, y + 43, L"受信待ち", 0x708488);
#ifdef CARD_CONTEXT
        label(dc, 18, r.bottom - 25, L"F2 色と印   F3 編集   F5 送る   F6 取り込む", 0x4b686c);
#else
        label(dc, 18, r.bottom - 25, L"F10  メニュー    Esc  終了", 0x4b686c);
#endif
    }
    CHECK(EndPaint(h, &paint), 51);
}
