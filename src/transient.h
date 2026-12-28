// A temporary, opaque rectangle belongs to one client's next presentation.
// The broker never accepts a backing address or an owner in the request.
// Keep the other client's in-progress draws independent.
// Pack the temporary rectangle independently of its client origin.
// In the tall four-process mode bound each menu at 196608 pixels to
// preserve the broker's existing address-space ceiling.
#define OverlayPixels (MaxSurfaceWidth * (tall_screen ? 192u : MaxHeight))
typedef struct {
    unsigned view;
    PopupBox box;
    u8 *pixels;
} TransientSurface;
static TransientSurface *transients;
static void setup_transients(unsigned count) {
    transients = (TransientSurface *)reserve(count * sizeof *transients);
    u8 *pixels = reserve(count * OverlayPixels * 3);
    for (unsigned i = 0; i < count; i++)
        transients[i].pixels = pixels + i * OverlayPixels * 3;
}
static u8 *transient_pixel(TransientSurface *s, unsigned x, unsigned y) {
    x -= s->box.x;
    y -= s->box.y;
    if (x >= s->box.w || y >= s->box.h)
        fail("outside overlay", s->view);
    return s->pixels + 3 * (s->box.w * y + x);
}
static int start_transient(unsigned owner, PaintArea *area, Message *m) {
    if (!desktop || !transients || !m->view || !m->value || transients[owner].view)
        return 0;
    unsigned left = m->value & 4095, top = m->value >> 12 & 4095;
    unsigned right = m->value >> 24 & 4095, bottom = m->value >> 36 & 4095;
    if (left >= right || top >= bottom || (right - left) * (bottom - top) > OverlayPixels)
        return 0;
    m->a = (m->a & ~3u) | DirectDC;
    if (!clip_begin(owner, area, m))
        return 0;
    // clip_begin has validated both the local bounds and the translation.
    TransientSurface *s = &transients[owner];
    s->view = m->view;
    s->box = (PopupBox){area->x + (int)left, area->y + (int)top, right - left, bottom - top};
    area->transient = s->pixels;
    memset(s->pixels, 0, 3 * s->box.w * s->box.h);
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
        u8 *overlay = transient_pixel(s, b.x, y);
        memcpy(line, client, 3 * b.w);
        memcpy(client, overlay, 3 * b.w);
        memcpy(overlay, line, 3 * b.w);
        frames->touched[owner][y] = 1;
    }
}
