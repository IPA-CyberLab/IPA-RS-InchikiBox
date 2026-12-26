// Each client paints in its own coordinates. Layout remains the same
// when the worker order is reversed or the peer is not connected.
enum {
    Paper = 0xfcfaf5,
    White = 0xffffff,
    Ink = 0x192f39,
    Slate = 0x586a74,
    Grey = 0xe9e9e1,
    Line = 0xd4dad5
};
static U rgb(U value) {
    return ((value & 255) << 16) | (value & 0xff00) | (value >> 16);
}
static void tile(H dc, int x, int y, int w, int h, U color) {
    Rect r = {x, y, x + w, y + h};
    H brush = CreateSolidBrush(rgb(color));
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 35);
}
static U length(const W *text) {
    U i = 0;
    while (text[i])
        i++;
    return i;
}
static void put(H dc, int x, int y, const W *text, U color) {
    U n = length(text);
    if (n)
        CHECK(SetTextColor(dc, rgb(color)) != ~0u && TextOutW(dc, x, y, text, n), 36);
}
static int width(H dc, const W *text) {
    Size size;
    CHECK(GetTextExtentPoint32W(dc, text, length(text), &size), 37);
    return size.x;
}
static void envelope(H dc, int x, int y, U base, U flap) {
    tile(dc, x, y, 29, 19, base);
    for (int i = 0; i < 7; i++) {
        tile(dc, x + 1 + 2 * i, y + 1 + i, 3, 2, flap);
        tile(dc, x + 25 - 2 * i, y + 1 + i, 3, 2, flap);
    }
}
static void header(H dc) {
    tile(dc, 0, 0, 464, 328, Paper);
    tile(dc, 0, 0, 464, 50, Navy);
    envelope(dc, 20, 15, Soft, Navy);
    put(dc, 63, 17, L"ことづて", White);
    put(dc, 145, 17, L"/", Soft);
    put(dc, 166, 17, MACHINE, White);
    const W *to = L"宛先   " Destination;
    put(dc, 439 - width(dc, to), 17, to, Soft);
    tile(dc, 20, 317, 424, 1, Line);
}
static void panel(H dc) {
    tile(dc, 0, 0, 424, 104, Wash);
    put(dc, 14, 11, L"メッセージ", Navy);
    put(dc, 311, 11, L"全角 22 文字", Accent);
}
static void field(H dc) {
    int active = GetFocus() == edit;
    tile(dc, 0, 0, 400, 54, active ? Accent : Line);
    tile(dc, 2, 2, 396, 50, White);
    if (!entered && !composing && !active)
        put(dc, 12, 19, L"クリックして入力", Slate);
    int end = 12;
    if (entered) {
        put(dc, end, 19, draft, Ink);
        end += width(dc, draft);
    }
    if (composing) {
        int w = width(dc, preview);
        tile(dc, end, 15, w, 24, Wash);
        put(dc, end, 19, preview, Navy);
        tile(dc, end, 38, w, 2, Accent);
        end += w;
    }
    if (active)
        tile(dc, end + 1, 16, 2, 22, Accent);
}
static void button(H h, H dc) {
    Rect r;
    CHECK(GetClientRect(h, &r), 38);
    U live = pressed == h && inside;
    U disabled = (h == erase || h == send) && (!entered || composing);
    U bg = live ? Navy : disabled ? Grey : h == send ? Accent : White;
    U fg = live ? White : disabled ? Slate : h == send ? White : Accent;
    const W *label = h == erase  ? L"消去"
                     : h == mode ? (open ? L"あ  かな入力" : L"A   英数入力")
                     : sent == 1 ? L"送信しました"
                     : sent == 2 ? L"送信できません"
                                 : L"送信";
    tile(dc, 0, 0, r.right, r.bottom, live || disabled || h == send ? bg : Line);
    tile(dc, 1, 1, r.right - 2, r.bottom - 2, bg);
    put(dc, (r.right - width(dc, label)) / 2, 10 + live, label, fg);
}
static void inbox(H dc) {
    tile(dc, 0, 0, 424, 82, Grey);
    tile(dc, 0, 0, 4, 82, Accent);
    put(dc, 16, 12, history ? L"ひとつ前の受信" : L"受信", Accent);
    const W *text = history ? previous : received;
    if (*text) {
        const W *sender = Destination L" より";
        put(dc, 406 - width(dc, sender), 12, sender, Slate);
        put(dc, 16, 44, text, Ink);
    } else
        put(dc, 16, 44, L"まだ届いていません", Slate);
}
static void paint(H h) {
    Paint ps;
    H dc = BeginPaint(h, &ps);
    CHECK(dc && ps.dc == dc && SetBkMode(dc, 1), 39);
    if (h == window)
        header(dc);
    else if (h == edit)
        field(dc);
    else if (h == compose)
        panel(dc);
    else if (h == incoming)
        inbox(dc);
    else
        button(h, dc);
    CHECK(EndPaint(h, &ps), 40);
}
