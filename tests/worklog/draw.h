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
enum {
    Ink = 0x172f43,
    Sub = 0x476279,
    Paper = 0xf4f7fb,
    Rule = 0xdce5ef,
    White = 0xffffff,
    Blue = 0x25579d,
    Mist = 0xdfeaff,
    Green = 0x00735b
};
static const U colors[] = {Green, 0x985403, 0xb13643};
static const U soft[] = {0xd9f3e9, 0xffefd1, 0xffe2e2};
static void number(H dc, int x, int y, U n, U rgb) {
    W buf[11];
    decimal(buf, n);
    label(dc, x, y, buf, rgb);
}
static void heading_bar(H dc, int width) {
    fill(dc, (Rect){0, 0, width, 44}, Ink);
    for (int i = 0; i < 3; i++)
        fill(dc, (Rect){17 + i * 7, 22 - i * 5, 21 + i * 7, 31}, i == 2 ? 0x8ef1cb : 0x79b6fd);
    label(dc, 50, 14, viewer ? (archive ? L"保存した履歴" : L"今回の履歴") : L"記録を追加", White);
    if (viewer) {
        label(dc, width - 148, 14, archive ? L"作業記録.tsv" : L"直近の16件まで", 0xbcd7f7);
        number(dc, 193, 14, visible, 0x8ef1cb);
        label(dc, 216, 14, L"件", White);
    } else {
        label(dc, width - 138, 14, L"送信済み", 0xbcd7f7);
        number(dc, width - 62, 14, sent, 0x8ef1cb);
    }
}
static void compose(H dc) {
    label(dc, 18, 59, L"種類", Ink);
    for (int i = 0; i < 3; i++) {
        int x = 64 + i * 88, chosen = level == (U)i;
        fill(dc, (Rect){x, 52, x + 80, 82}, chosen ? colors[i] : White);
        label(dc, x + 24, 59, levels[i], chosen ? White : colors[i]);
    }
    label(dc, 338, 59, L"F2 切替", Sub);
    label(dc, 18, 95, L"本文", Ink);
    label(dc, 287, 95, L"21文字まで", Sub);
    fill(dc, (Rect){17, 117, 397, 151}, 0x96acbe);
    fill(dc, (Rect){18, 162, 396, 198}, Blue);
    label(dc, 120, 172, L"履歴に追加  Enter", White);
    fill(dc, (Rect){18, 212, 396, 213}, Rule);
    label(dc, 18, 225, L"直前の記録", Sub);
    if (sent) {
        label(dc, 118, 225, levels[last.level], colors[last.level]);
        label(dc, 18, 248, last.text, Ink);
    } else
        label(dc, 18, 248, L"まだ送信していません", Sub);
}
static void history(H dc, int width) {
    for (int i = 0; i < 4; i++) {
        int x = 16 + i * 86, k = (i + 3) % 4, chosen = filter == (U)k;
        fill(dc, (Rect){x, 52, x + 79, 80}, chosen ? Blue : White);
        label(dc, x + (k == 3 ? 15 : 23), 58, levels[k], chosen ? White : Sub);
    }
    label(dc, width - 153, 58, L"F3 絞込   F5 最新", Sub);
    if (!visible)
        label(dc, 20, 146,
              filter == 3 ? L"左の画面から最初の記録を追加してください"
                          : L"この種類の記録はありません",
              Sub);
    for (U i = first; i < visible && i < first + Page; ++i) {
        int y = 88 + 30 * (i - first);
        Note *note = row(i);
        U k = note->level;
        fill(dc, (Rect){16, y, width - 20, y + 29}, selection == i ? Mist : White);
        fill(dc, (Rect){16, y, 20, y + 29}, selection == i ? Blue : Rule);
        number(dc, 29, y + 6, note->serial, Sub);
        fill(dc, (Rect){113, y + 3, 157, y + 26}, soft[k]);
        label(dc, 119, y + 6, levels[k], colors[k]);
        label(dc, 169, y + 6, note->text, Ink);
    }
    if (visible > Page) {
        int y = 88 + 150 * first / visible;
        fill(dc, (Rect){width - 15, 88, width - 11, 238}, Rule);
        fill(dc, (Rect){width - 15, y, width - 11, y + 150 * Page / visible}, Blue);
    }
    static const W *const actions[] = {L"保存 Ctrl+S", L"開く Ctrl+O", L"コピー Ctrl+C",
                                       L"最新 F5"};
    for (int i = 0; i < 4; i++) {
        int x = 16 + 130 * i;
        int disabled = (!i && (archive || !current->n)) || (i == 2 && !visible);
        fill(dc, (Rect){x, 247, x + 123, 279}, disabled ? Rule : !i ? Blue : White);
        label(dc,
              x + (!i || i == 1 ? 10
                   : i == 2     ? 2
                                : 28),
              255, actions[i],
              disabled ? Sub
              : !i     ? White
                       : Blue);
    }
}
static void render(H h) {
    Paint paint;
    Rect r;
    H dc = BeginPaint(h, &paint);
    CHECK(dc && SetBkMode(dc, 1) && GetClientRect(h, &r), 51);
    fill(dc, r, Paper);
    if (r.right >= (viewer ? 530 : 404) && r.bottom >= 310) {
        heading_bar(dc, r.right);
        if (viewer)
            history(dc, r.right);
        else
            compose(dc);
        fill(dc, (Rect){0, r.bottom - 28, r.right, r.bottom}, Rule);
        label(dc, 16, r.bottom - 22, status, Ink);
        label(dc, r.right - 102, r.bottom - 22, L"Esc 終了", Sub);
    }
    CHECK(EndPaint(h, &paint), 52);
}
