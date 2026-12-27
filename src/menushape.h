// Both sides know the placement rule. Only a set of system actions,
// a disabled mask and the current selection cross the process boundary.
enum {
    RestoreRow,
    MoveRow,
    SizeRow,
    MinimizeRow,
    MaximizeRow,
    DividerRow,
    CloseRow,
    SystemRows,
    MenuWidth = 234,
    MenuHeight = 27,
    MenuDivider = 9,
    MenuPadding = 5,
    MenuMask = (1u << SystemRows) - 1
};
typedef struct {
    PopupBox rect;
    unsigned mask, disabled, selected; // One-based highlight. Zero means none.
} MenuPanel;
static unsigned command_height(unsigned row) {
    return row == DividerRow ? MenuDivider : MenuHeight;
}
static PopupBox menu_bounds(unsigned mask, int x, int y) {
    int h = 2 * MenuPadding;
    for (unsigned i = 0; i < SystemRows; i++)
        if (mask & (1u << i))
            h += command_height(i);
    if (x > Tiles * Width - MenuWidth)
        x = Tiles * Width - MenuWidth;
    if (y > Height - h)
        y = Height - h;
    return (PopupBox){x > 0 ? x : 0, y > 0 ? y : 0, MenuWidth, h};
}
static unsigned menu_row(const MenuPanel *panel, int x, int y, int *offset) {
    const PopupBox box = panel->rect;
    if ((u32)x - (u32)box.x >= box.w || (u32)y - (u32)box.y >= box.h)
        return 0;
    int top = box.y + MenuPadding;
    for (unsigned i = 0; i < SystemRows; i++) {
        if (!(panel->mask & (1u << i)))
            continue;
        int h = command_height(i);
        if (y >= top && y < top + h) {
            if (offset)
                *offset = y - top;
            return i + 1;
        }
        top += h;
    }
    return 0;
}
