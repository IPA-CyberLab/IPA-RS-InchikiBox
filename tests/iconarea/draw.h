enum { Ink = 0x142f45, Faint = 0x506b81, Cloud = 0xeff4f8, Paper = 0xffffff };
static U color(U rgb) {
    return (rgb >> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
}
static void box(H dc, int x, int y, int w, int h, U rgb) {
    H brush = CreateSolidBrush(color(rgb));
    Rect r = {x, y, x + w, y + h};
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 60);
}
static void text(H dc, int x, int y, const W *s, U rgb) {
    CHECK(SetTextColor(dc, color(rgb)) != ~0u && TextOutW(dc, x, y, s, length(s)), 61);
}
static void draw(H h) {
    Paint p;
    H dc = BeginPaint(h, &p);
    if (!dc)
        return;
    U accent = second ? 0x6542b5 : 0x00796b;
    U tint = second ? 0xefe9fb : 0xe0f4ef;
    box(dc, 0, 0, 474, 270, Paper);
    box(dc, 0, 0, 474, 6, accent);
    CHECK(SetBkMode(dc, 1), 62);
    box(dc, 20, 22, 32, 30, accent);
    text(dc, 28, 29, second ? L"02" : L"01", Paper);
    text(dc, 66, 29, second ? L"作業メモ" : L"受信箱", Ink);
    int enabled = present && !hidden;
    box(dc, 198, 20, 120, 34, enabled ? tint : Cloud);
    text(dc, 218, 29,
         showing   ? L"通知を消す"
         : pending ? L"待機を取消"
                   : L"通知を送る",
         enabled ? accent : Faint);
    text(dc, 342, 29, !present ? L"登録解除" : hidden ? L"非表示" : L"表示中", Faint);
    box(dc, 20, 68, 434, 78, tint);
    text(dc, 36, 82, second ? L"メモの確認回数" : L"受信箱の確認回数", accent);
    W digits[3] = {'0' + count / 10, '0' + count % 10, 0};
    text(dc, 36, 112, digits, Ink);
    text(dc, 64, 112,
         last == 1   ? L"回    アイコンを選択しました"
         : last == 2 ? L"回    履歴を消去しました"
         : last == 3 ? L"回    通知を確認しました"
         : last == 4 ? L"回    通知の表示時間が過ぎました"
         : last == 5 ? L"回    通知を閉じました"
                     : L"回    右下のアイコンで操作できます",
         Ink);
    text(dc, 24, 163, L"左クリックで加算    右クリックでリセット", Faint);
    box(dc, 20, 202, 210, 44, !present ? Cloud : accent);
    text(dc, 68, 216, hidden ? L"再表示する" : L"一時的に隠す", present ? Paper : Faint);
    box(dc, 244, 202, 210, 44, Cloud);
    text(dc, 294, 216, present ? L"登録を解除" : L"再登録する", Ink);
    CHECK(EndPaint(h, &p), 63);
}
