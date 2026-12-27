enum { Paper = 0xf5f5f0, White = 0xffffff, Soft = 0xe2e7e4, Muted = 0x4d6267, Alert = 0xa6371c };
static U color(U c) {
    return (c >> 16) | (c & 0xff00) | ((c & 255) << 16);
}
static void fill(H dc, int x, int y, int width, int height, U c) {
    H brush = CreateSolidBrush(color(c));
    Rect box = {x, y, x + width, y + height};
    CHECK(brush && FillRect(dc, &box, brush) && DeleteObject(brush), 42);
}
static void label(H dc, int x, int y, const W *s, U c) {
    int n = length(s);
    if (n)
        CHECK(SetTextColor(dc, color(c)) != ~0u && TextOutW(dc, x, y, s, n), 43);
}
static void button(H dc, int x, int y, int width, const W *s, int active) {
    fill(dc, x, y, width, 30, active ? Ink : Soft);
    label(dc, x + (width - 16 * (int)length(s)) / 2, y + 7, s, active ? White : Ink);
}
static void paint(H h) {
    Paint p;
    H dc = BeginPaint(h, &p);
    CHECK(dc && SetBkMode(dc, 1), 44);
    fill(dc, 0, 0, 464, 344, Paper);
    fill(dc, 0, 0, 464, 48, Ink);
    for (int i = 0; i < 3; i++) {
        int x = 20 + i * 9;
        fill(dc, x, 16 - i * 2, 7, 18 + i * 2, Accent);
        fill(dc, x + 2, 29, 3, 2, Ink);
    }
    label(dc, 61, 16, L"共有書庫", White);
    label(dc, 142, 16, HERE, Accent);
    fill(dc, 290, 21, 7, 7, Accent);
    label(dc, 308, 16, L"自動更新", Accent);
    label(dc, 398, 16, ARCH, White);
    button(dc, 20, 58, 76, L"書庫", !archived);
    button(dc, 102, 58, 76, L"保管済", archived);
    fill(dc, 19, 94, 160, 170, 0xc5d2d1);
    button(dc, 20, 270, 76, L"新規", 0);
    button(dc, 102, 270, 76, archived ? L"戻す" : L"保管", 0);
    label(dc, 200, 65, L"文書名", Ink);
    label(dc, 284, 65, L"８字まで", Muted);
    button(dc, 364, 95, 80, L"改名", 0);
    label(dc, 200, 140, L"本文", Ink);
    label(dc, 362, 140, L"１３字まで", Muted);
    button(dc, 200, 207, 100, L"保存", 1);
    button(dc, 307, 207, 137, L"別名保存", 0);
    W total[] = L"全０件";
    total[1] += count;
    label(dc, 200, 248, total, Muted);
    if (stale)
        label(dc, 267, 248, L"他の操作で変更あり", Alert);
    else
        label(dc, 267, 248,
              dirty                  ? L"編集中"
              : opened.title.name[0] ? L"保存済"
                                     : L"新規文書",
              Ink);
    button(dc, 200, 270, 90, kana ? L"かな" : L"英字", kana);
    button(dc, 297, 270, 147, L"再読込", 0);
    fill(dc, 0, 310, 464, 34, 0xe8eae4);
    fill(dc, 0, 310, 5, 34, stale ? Alert : Ink);
    label(dc, 20, 319, feedback, stale ? Alert : Ink);
    CHECK(EndPaint(h, &p), 45);
}
