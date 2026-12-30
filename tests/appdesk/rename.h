// The description is the visible label. Renaming never changes the
// .lnk filename, the executable or the window class used for activation.
enum { Apply = 4, Cancel, Rename };
static H field;
static const W *warning;
typedef struct {
    int left, top, x, large;
} LabelLayout;
static LabelLayout label_layout(Rect r) {
    int large = r.right >= 460;
    int left = (r.right - (large ? 430 : 204)) / 2, top = (r.bottom - 232) / 2;
    return (LabelLayout){left, top, left + (large ? 226 : 0) + 14, large};
}
static void paint_label(H dc, Rect r) {
    LabelLayout g = label_layout(r);
    int x = g.x, y = g.top;
    U ink = theme[selected];
    block(dc, 0, 0, r.right, r.bottom, dark);
    if (g.large) {
        block(dc, g.left, y, 226, 232, tint[selected]);
        block(dc, g.left, y, 226, 5, tab[selected]);
        symbol(dc, g.left + 89, y + 47, selected);
        text(dc, g.left + 27, y + 127, label[selected], ink);
        text(dc, g.left + 27, y + 161, details[selected], dark);
    }
    block(dc, x - 14, y, 204, 232, paper);
    block(dc, x - 14, y, 204, 5, 0xf7b756);
    text(dc, x, y + 21, L"表示名の変更", dark);
    text(dc, x, y + 48, label[selected], ink);
    block(dc, x - 1, y + 75, 178, 34, ink);
    text(dc, x, y + 119, warning ? warning : L"7 文字まで", warning ? 0x9e3038 : ink);
    block(dc, x, y + 151, 82, 34, pressed == Apply ? dark : ink);
    block(dc, x + 94, y + 151, 82, 34, pressed == Cancel ? tab[selected] : tint[selected]);
    text(dc, x + 25, y + 160, L"保存", paper);
    text(dc, x + 119, y + 160, L"取消", dark);
    text(dc, x, y + 200, L"Enter 保存  Esc 取消", dark);
}
static int edit_hit(int px, int py, Rect r) {
    LabelLayout g = label_layout(r);
    if (contains(px, py, g.x, g.top + 151, 82, 34))
        return Apply;
    if (contains(px, py, g.x + 94, g.top + 151, 82, 34))
        return Cancel;
    return 0;
}
static void rename_card(void) {
    if (field || broken[selected])
        return;
    LabelLayout g = label_layout(area());
    warning = 0;
    field = CreateWindowExW(0, L"EDIT", captions[selected], 0x50010080, g.x, g.top + 76, 176, 32,
                            window, (H)71, instance, 0);
    CHECK(field, 28);
    SendMessageW(field, 0xc5, NameLimit, 0);
    SendMessageW(field, 0xd3, 3, 0x80008);
    SetFocus(field);
    SendMessageW(field, 0xb1, 0, ~(Word)0);
}
static void end_rename(int apply) {
    if (!field)
        return;
    if (apply) {
        W fresh[NameLimit + 2] = {0};
        GetWindowTextW(field, fresh, NameLimit + 2);
        if (!valid_caption(fresh))
            warning = L"名前を入力";
        else if (!card(selected, 0, fresh))
            warning = L"保存失敗";
        else
            warning = 0;
        if (warning) {
            SetFocus(field);
            return;
        }
    }
    H old = field;
    field = 0;
    CHECK(DestroyWindow(old), 29);
    SetFocus(window);
}
