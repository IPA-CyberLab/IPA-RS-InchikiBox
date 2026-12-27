// A menu may overlap a peer only in the same workspace and only while its
// caller owns foreground and pointer capture. All item positions, symbols
// and Japanese labels are created here. No guest drawing path uses them.
static struct {
    unsigned owner;
    MenuPanel panel;
} shown_menu;
static void menu_line_text(u8 *line, int x, int end, int y, const u16 *s, u32 color) {
    if ((unsigned)y >= 16)
        return;
    for (; *s; s++) {
        const u8 *g = glyph(*s);
        int w = little16(g + 4);
        if (x + w > end)
            break;
        unsigned row = little16(g + 6 + 2 * y);
        for (int j = 0; j < w; j++)
            if ((unsigned)(x + j) < Tiles * Width && (row & (1u << j)))
                title_pixel(line, x + j, color);
        x += w;
    }
}
static void menu_overlay(u8 *line, int y) {
    if (!shown_menu.owner || shown_menu.owner != keyboard_owner ||
        shown_menu.owner != capture_owner)
        return;
    MenuPanel *p = &shown_menu.panel;
    PopupBox box = p->rect;
    if ((unsigned)(y - box.y) >= box.h)
        return;
    int left = box.x, end = box.x + (int)box.w;
    int dy = 0;
    unsigned which = menu_row(p, left, y, &dy);
    int active = which && which == p->selected;
    int disabled = which && (p->disabled & (1u << (which - 1)));
    for (int x = left; x < end; x++) {
        int edge = x == left || x + 1 == end || y == box.y || y + 1 == box.y + (int)box.h;
        u32 fill =
            active && x >= left + 4 && x < end - 4 ? (disabled ? 0xe5ebee : 0x1d6572) : 0xfbfdfd;
        if (which == DividerRow + 1 && dy == 4 && x > left + 12 && x < end - 12)
            fill = 0xc0cfd3;
        title_pixel(line, x, edge ? 0x314d5c : fill);
    }
    if (!which || which == DividerRow + 1)
        return;
    static const u16 *const labels[SystemRows] = {
        u"元のサイズに戻す", u"移動", u"サイズ変更", u"最小化", u"最大化", u"", u"閉じる"};
    static const u16 *const keys[SystemRows] = {u"R", u"M", u"S", u"N", u"X", u"", u"C"};
    unsigned index = which - 1;
    u32 ink = disabled ? 0x849198 : active ? 0xffffff : 0x213d4b;
    menu_line_text(line, left + 34, end - 23, dy - 5, labels[index], ink);
    menu_line_text(line, end - 22, end - 4, dy - 5, keys[index], ink);
    int button = index == MinimizeRow ? HitMinimum : index == CloseRow ? HitClose : HitMaximum;
    if (index == MoveRow || index == SizeRow) {
        int oy = dy - 13;
        for (int ox = -5; ox <= 5; ox++) {
            int diagonal = ox == oy && oy >= -4 && oy <= 4;
            if ((index == MoveRow && (!oy || (!ox && oy >= -5 && oy <= 5))) ||
                (index == SizeRow &&
                 (diagonal || (oy == 4 && ox >= 0 && ox < 4) || (ox == 4 && oy >= 0 && oy < 4))))
                title_pixel(line, left + 17 + ox, ink);
        }
    } else
        for (int x = -5; x <= 5; ++x)
            if (title_symbol(button, x, dy - 13, index == RestoreRow))
                title_pixel(line, left + 17 + x, ink);
}
