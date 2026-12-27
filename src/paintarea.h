// Coordinates and dirty bits stay in the DC's logical coordinate system.
// Translate only at the final pixel access, using a broker-validated origin.
// No operation carries a client index. The calling pipe selects the client.
typedef struct {
    Region update, clip;
    int painting, x, y;
    unsigned w, h;
    u64 bounds, visible;
    u8 *transient;
} PaintArea;
enum { RetainDirty = 1, DirectDC = 2, TransientDC = 3 };
static u64 pack_region(unsigned l, unsigned t, unsigned r, unsigned b) {
    return l | (t << 12) | ((u64)r << 24) | ((u64)b << 36);
}
static int within_region(u64 box, unsigned x, unsigned y) {
    return x >= (box & 4095) && x < (box >> 24 & 4095) && y >= (box >> 12 & 4095) &&
           y < (box >> 36 & 4095);
}
static int valid_area(int x, int y, unsigned w, unsigned h, u64 visible, unsigned width,
                      unsigned height) {
    if (!w || w > (unsigned)SurfaceWidth || !h || h > (unsigned)ScreenHeight ||
        (visible & ~RegionMask))
        return 0;
    if (!visible)
        return 1;
    unsigned l = visible & 4095, t = visible >> 12 & 4095;
    unsigned r = visible >> 24 & 4095, b = visible >> 36 & 4095;
    return l < r && t < b && r <= w && b <= h && x + (long)l >= 0 && y + (long)t >= 0 &&
           x + (long)r <= width && y + (long)b <= height;
}
static void intersect_area(Region *region, u64 box) {
    int l = box & 4095, t = box >> 12 & 4095;
    int r = box >> 24 & 4095, b = box >> 36 & 4095;
    change_region(region, 0, 0, SurfaceWidth, t, 0);
    change_region(region, 0, b, SurfaceWidth, ScreenHeight, 0);
    change_region(region, 0, t, l, b, 0);
    change_region(region, r, t, SurfaceWidth, b, 0);
}
// A child may be partially outside any ancestor, or entirely invisible.
// Both GetDC and BeginPaint get the same outer limit. Only BeginPaint
// consumes the pending region and can add holes to the returned clip.
static int clip_begin(unsigned owner, PaintArea *p, Message *m) {
    if (p->painting || m->n)
        return 0;
    unsigned width = client_width(owner), height = client_height(owner);
    unsigned kind = m->a & 3;
    int cropped = m->view || (m->a >> 4);
    if (cropped) {
        unsigned w = m->a >> 4 & 4095, h = m->a >> 16;
        if ((!m->view && (m->b || m->c || w != width || h != height)) || kind > DirectDC ||
            (m->a & 12) || !valid_area((int)m->b, (int)m->c, w, h, m->value, width, height))
            return 0;
        p->x = m->b;
        p->y = m->c;
        p->w = w;
        p->h = h;
        p->visible = m->value;
    } else {
        if (m->a > 1 || m->b || m->c || m->value)
            return 0;
        p->x = p->y = 0;
        p->w = width;
        p->h = height;
        p->visible = pack_region(0, 0, width, height);
    }
    p->painting = 1;
    if (kind == DirectDC) {
        p->bounds = p->visible | ((p->visible ? 2ul : 1ul) << 48);
    } else {
        replace_region(&p->clip, &p->update);
        if (cropped)
            intersect_area(&p->clip, p->visible);
        p->bounds = describe_region(&p->clip);
        if (kind != RetainDirty)
            replace_region(&p->update, 0);
    }
    m->value = p->bounds;
    return 1;
}
static int adjust_region(unsigned owner, PaintArea *area, Message *msg) {
    unsigned width = client_width(owner), height = client_height(owner);
    int right = (int)msg->c, bottom = (int)msg->value;
    if (msg->view) {
        width = msg->value >> 32 & 65535;
        height = msg->value >> 48;
        if (!width || width > (unsigned)SurfaceWidth || !height || height > (unsigned)ScreenHeight)
            return 0;
    }
    if (right > (int)width)
        right = width;
    if (bottom > (int)height)
        bottom = height;
    change_region(&area->update, (int)msg->a, (int)msg->b, right, bottom, msg->op == AddUpdate);
    msg->value = describe_region(&area->update);
    return 1;
}
