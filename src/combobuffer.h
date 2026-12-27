// The drop list uses the same bounded string and item store as LISTBOX.
// Keep it in the existing control union so unopened lists touch no pages.
enum {
    ComboDropList = 3,
    ComboSort = 0x100,
    ComboStrings = 0x200,
    ComboFreeHeight = 0x400,
    ComboUpper = 0x2000,
    ComboLower = 0x4000,
    ComboFieldHeight = 18,
    ComboBorder = 6
};
typedef struct {
    ListData list;
    int wheel, hot;
    unsigned transition;
    unsigned field, drop_height, width, extended, open, tracking;
} ComboData;
static void combo_initialize(ComboData *b, unsigned height) {
    list_initialize(&b->list);
    b->wheel = b->transition = 0;
    b->hot = -1;
    b->field = ComboFieldHeight;
    b->drop_height = height > b->field + ComboBorder ? height - b->field - ComboBorder : 0;
    b->width = b->extended = b->open = b->tracking = 0;
}
static int combo_rows(const ComboData *b) {
    return list_rows(&b->list, b->drop_height);
}
