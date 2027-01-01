// Logical descriptors are retained in guest order. Use a single immutable
// bitmap face with per-selection sizing and style for realization.
enum {
    FontSlots = 32,
    StockFontBase = 0x13800300,
    SystemFont = StockFontBase + 13,
    LogFontPrefix = 28,
    FaceCharacters = 32
};
typedef struct {
    u64 id;
    FontScale scale;
    u8 prefix[LogFontPrefix];
    u16 family[FaceCharacters];
} LogicalFont;
static LogicalFont logical_fonts[FontSlots];
// WM_SETFONT borrows an HFONT independently of any active paint DC.
// Slots include suspended controls until their final WM_NCDESTROY.
static u64 control_fonts[ChildLimit + 1];
static const LogicalFont bitmap_stock = {.scale = {16, 16, 0},
                                         .prefix = {[0] = 16, [16] = 0x90, [17] = 1, [23] = 128},
                                         .family = {'I', 'B', '1', '6'}};
static int stock_font(unsigned index) {
    return (index >= 10 && index <= 14) || index == 16 || index == 17;
}
static const LogicalFont *font_by_id(u64 id) {
    if (id >= StockFontBase && id <= StockFontBase + 17 && stock_font(id - StockFontBase))
        return &bitmap_stock;
    if (issued_type(id) != ObjFont)
        return 0;
    for (unsigned i = 0; i < FontSlots; i++)
        if (logical_fonts[i].id == id)
            return logical_fonts + i;
    return 0;
}
static u64 release_font(u64 id, const LogicalFont *selected) {
    if (selected == &bitmap_stock)
        return 1;
    for (unsigned i = 0; i <= ChildLimit; i++)
        if (control_fonts[i] == id || (display_context[i] && display_context[i]->font == id))
            return 0;
    for (unsigned i = 0; i < MemoryDCs; i++)
        if (memory_dc[i].id && memory_dc[i].font == id)
            return 0;
    // Custom slots are reusable, but an issued handle is not.
    for (unsigned i = 0; i < FontSlots; i++)
        if (logical_fonts[i].id == id) {
            memset(&logical_fonts[i], 0, sizeof logical_fonts[i]);
            return 1;
        }
    return 0;
}
