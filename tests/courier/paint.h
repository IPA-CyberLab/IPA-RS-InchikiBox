enum {
    Paper = 0xf6f4ee,
    White = 0xffffff,
    Muted = 0x52616a,
    Done = 0x1d725b,
    Attention = 0xa44827
};
static U color(U c) {
    return (c >> 16) | (c & 0xff00) | ((c & 255) << 16);
}
static void fill(H dc, int x, int y, int width, int height, U c) {
    H brush = CreateSolidBrush(color(c));
    Rect box = {x, y, x + width, y + height};
    CHECK(brush && FillRect(dc, &box, brush) && DeleteObject(brush), 42);
}
static void label(H dc, int x, int y, const W *s, U c) {
    U n = 0;
    while (s[n])
        n++;
    if (n)
        CHECK(SetTextColor(dc, color(c)) != ~0u && TextOutW(dc, x, y, s, n), 43);
}
static void envelope(H dc) {
    fill(dc, 20, 15, 28, 18, Accent);
    for (int i = 0; i < 7; i++) {
        fill(dc, 20 + 2 * i, 15 + i, 2, 2, Ink);
        fill(dc, 46 - 2 * i, 15 + i, 2, 2, Ink);
    }
}
static void button(H dc, int x, int y, int width, const W *caption, int letters, int active) {
    fill(dc, x, y, width, 30, active ? Ink : 0xe1e4df);
    label(dc, x + (width - letters * 16) / 2, y + 7, caption, active ? White : Muted);
}
static void paint(H h) {
    Paint p;
    H dc = BeginPaint(h, &p);
    CHECK(dc && SetBkMode(dc, 1), 44);
    fill(dc, 0, 0, 464, 344, Paper);
    fill(dc, 0, 0, 464, 48, Ink);
    envelope(dc);
    label(dc, 62, 16, L"回覧板", White);
    label(dc, 128, 16, HERE, Accent);
    label(dc, 327, 16, L"接続中", Accent);
    label(dc, 398, 16, ARCH, White);
    label(dc, 20, 62, L"下書き", Ink);
    label(dc, 94, 62, OTHER L"へ", Muted);
    label(dc, 352, 62, L"２０字まで", Muted);
    button(dc, 20, 126, 80, kana ? L"かな" : L"英字", 2, kana);
    button(dc, 110, 126, 80, L"消去", 2, 0);
    button(dc, 270, 126, 80, L"保存", 2, 0);
    button(dc, 360, 126, 84, L"送信", 2, 1);
    label(dc, 20, 169, L"送信", Muted);
    if (record.issued) {
        int read = record.issued == record.confirmed;
        label(dc, 68, 169, read ? L"確認済" : L"確認待", read ? Done : Attention);
        label(dc, 124, 169, record.sent, Ink);
    } else
        label(dc, 68, 169, L"未送信", Muted);
    int pending = record.received && record.received != record.read;
    fill(dc, 20, 202, 424, 86, White);
    fill(dc, 20, 202, 4, 86, pending ? Attention : Done);
    label(dc, 35, 218, OTHER L"から", Ink);
    if (record.received)
        label(dc, 135, 218, pending ? L"新着" : L"確認済", pending ? Attention : Done);
    button(dc, 344, 209, 84, L"確認", 2, pending);
    label(dc, 35, 255, record.received ? record.item : L"まだ届いていません",
          record.received ? Ink : Muted);
    fill(dc, 0, 299, 464, 45, 0xe9e9e2);
    label(dc, 20, 314, feedback, Ink);
    CHECK(EndPaint(h, &p), 45);
}
