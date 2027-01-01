// One bounded pool per worker, not an array in every window. Links are
// one-based pool indices. Owner and object identities are never recycled.
// No window pointer, guest address, screen clip or drawing authority is saved.
enum { SavedLimit = 64 };
typedef struct {
    u64 owner, brush, font, image;
    u32 foreground, background, mode, stretch;
    int x, y;
    int current_x, current_y;
    u32 alignment;
    unsigned level, prior;
} SavedDC;
static SavedDC saved_dcs[SavedLimit];
static unsigned saved_count;
static unsigned dc_level(const ContextDC *dc) {
    return dc->saved ? saved_dcs[dc->saved - 1].level : 0;
}
static unsigned save_state_dc(ContextDC *dc) {
    for (unsigned i = 0; i < SavedLimit; i++) {
        SavedDC *s = saved_dcs + i;
        if (s->owner)
            continue;
        *s = (SavedDC){.owner = dc->id,
                       .brush = dc->brush,
                       .font = dc->font,
                       .image = dc->bitmap ? dc->bitmap->id : 0,
                       .foreground = dc->foreground,
                       .background = dc->background,
                       .mode = dc->mode,
                       .stretch = dc->stretch,
                       .current_x = dc->current_x,
                       .current_y = dc->current_y,
                       .alignment = dc->alignment,
                       .x = dc->brush_x,
                       .y = dc->brush_y,
                       .level = dc_level(dc) + 1,
                       .prior = dc->saved};
        dc->saved = i + 1;
        saved_count++;
        return s->level;
    }
    return error(8);
}
static int saved_selection(u64 object, const ContextDC *except) {
    if (!object || !saved_count)
        return 0;
    for (unsigned i = 0; i < SavedLimit; i++) {
        const SavedDC *s = saved_dcs + i;
        if (s->owner && (!except || s->owner != except->id) &&
            (s->brush == object || s->font == object || s->image == object))
            return 1;
    }
    return 0;
}
static void pop_saved(ContextDC *dc) {
    SavedDC *s = saved_dcs + dc->saved - 1;
    dc->saved = s->prior;
    *s = (SavedDC){0};
    saved_count--;
}
static void retire_dc(ContextDC *dc) {
    while (dc->saved)
        pop_saved(dc);
    dc->id = 0;
}
static int restore_state_dc(ContextDC *dc, int requested) {
    long depth = dc_level(dc);
    long target = requested < 0 ? depth + 1 + requested : requested;
    if (target <= 0 || target > depth)
        return error(87);
    const SavedDC *s = saved_dcs + dc->saved - 1;
    while (s->level > target)
        s = saved_dcs + s->prior - 1;
    const LogicalFont *font = font_by_id(s->font);
    Surface *image = s->image == MonoPixel ? initial_bitmap(dc) : surface_by_id(s->image);
    if (!font || !brush_by_id(s->brush) || (s->image && !image))
        return error(InvalidHandle);
    dc->foreground = s->foreground;
    dc->background = s->background;
    dc->mode = s->mode;
    dc->stretch = s->stretch;
    dc->brush = s->brush;
    dc->current_x = s->current_x;
    dc->current_y = s->current_y;
    dc->alignment = s->alignment;
    dc->brush_x = s->x;
    dc->brush_y = s->y;
    dc->font = s->font;
    dc->scale = font->scale;
    if (!dc->screen && !dc->kind) {
        dc->bitmap = image;
        dc->clip = image ? full_clip(image->width, image->height) : full_clip(1, 1);
    }
    while (dc_level(dc) >= target)
        pop_saved(dc);
    return 1;
}
