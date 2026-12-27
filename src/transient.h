// A temporary, opaque rectangle belongs to one client's next presentation.
// The broker never accepts a backing address or an owner in the request.
// Keep the other client's in-progress draws independent.
#define OverlayStride (workspace ? MaxSurfaceWidth : MaxWidth)
typedef struct {
    unsigned view;
    PopupBox box;
    u8 pixels[MaxSurfaceWidth * MaxHeight * 3];
} TransientSurface;
static TransientSurface *transients;
static int start_transient(unsigned owner, PaintArea *area, Message *m) {
    if (!desktop || !transients || !m->view || !m->value || transients[owner].view)
        return 0;
    m->a = (m->a & ~3u) | DirectDC;
    if (!clip_begin(owner, area, m))
        return 0;
    // clip_begin has validated both the local bounds and the translation.
    unsigned l = area->visible & 4095, t = area->visible >> 12 & 4095;
    unsigned r = area->visible >> 24 & 4095, b = area->visible >> 36 & 4095;
    TransientSurface *s = &transients[owner];
    s->view = m->view;
    s->box = (PopupBox){area->x + (int)l, area->y + (int)t, r - l, b - t};
    area->transient = s->pixels;
    for (unsigned y = 0; y < s->box.h; y++)
        memset(s->pixels + 3 * ((s->box.y + y) * OverlayStride + s->box.x), 0, 3 * s->box.w);
    return 1;
}
// Swap before publication and again on return. No application callbacks
// or broker requests run between the two operations. The second swap
// marks the covered rows dirty so closing the menu exposes the new content.
static void swap_transient(unsigned owner, TransientSurface *s) {
    PopupBox b = s->box;
    u8 line[MaxSurfaceWidth * 3];
    for (unsigned row = 0; row < b.h; row++) {
        unsigned y = b.y + row;
        u8 *client = surface_at(frames->painted, owner, b.x, y);
        u8 *overlay = s->pixels + 3 * (y * OverlayStride + b.x);
        memcpy(line, client, 3 * b.w);
        memcpy(client, overlay, 3 * b.w);
        memcpy(overlay, line, 3 * b.w);
        frames->touched[owner][y] = 1;
    }
}
