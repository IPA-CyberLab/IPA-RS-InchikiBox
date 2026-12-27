// TRIVERTEX data is counted and copied before the first pixel is drawn.
// Indices can be shared between meshes, and either input may itself
// occupy the destination DIB. Coordinates are limited before products.
typedef struct {
    int x, y;
    unsigned c[4];
} ShadeVertex;
static long shade_edge(const ShadeVertex *a, const ShadeVertex *b, int x, int y) {
    return (long)(b->x - a->x) * (y - a->y) - (long)(b->y - a->y) * (x - a->x);
}
static int shade_contains(const ShadeVertex *a, const ShadeVertex *b, long edge) {
    return edge > 0 || (!edge && (b->y < a->y || (b->y == a->y && b->x > a->x)));
}
static void shade_triangle(RasterArea *p, RasterBox r, const ShadeVertex *a, const ShadeVertex *b,
                           const ShadeVertex *c) {
    long area = shade_edge(a, b, c->x, c->y);
    if (!area)
        return;
    if (area < 0) {
        const ShadeVertex *tmp = b;
        b = c;
        c = tmp;
        area = -area;
    }
    for (int y = r.y; y < r.bottom; y++) {
        for (int x = r.x; x < r.right; x++) {
            long A = shade_edge(b, c, x, y), B = shade_edge(c, a, x, y), C = area - A - B;
            if (!shade_contains(b, c, A) || !shade_contains(c, a, B) || !shade_contains(a, b, C))
                continue;
            u32 pixel = 0;
            for (unsigned j = 0; j < 3; j++) {
                unsigned value = (A * a->c[j] + B * b->c[j] + C * c->c[j]) / area;
                pixel = (pixel << 8) | (value >> 8);
            }
            write_color(p, x, y, pixel);
        }
    }
}
static void shade_rect(RasterArea *p, RasterBox r, const ShadeVertex *a, const ShadeVertex *b,
                       int vertical) {
    if (vertical ? a->y > b->y : a->x > b->x) {
        const ShadeVertex *temp = a;
        a = b;
        b = temp;
    }
    int start = vertical ? a->y : a->x, length = (vertical ? b->y : b->x) - start;
    int step[4];
    for (unsigned j = 0; j < 4; j++)
        step[j] = ((int)b->c[j] - (int)a->c[j]) / length;
    for (int y = r.y; y < r.bottom; y++) {
        for (int x = r.x; x < r.right; x++) {
            int i = (vertical ? y : x) - start;
            u32 pixel = (a->c[3] + step[3] * i) >> 8;
            for (unsigned j = 0; j < 3; j++) {
                unsigned value = a->c[j] + step[j] * i;
                pixel = (pixel << 8) | (value >> 8);
            }
            write_color(p, x, y, pixel);
        }
    }
}
static u64 draw_gradient(ContextDC *dc, const u64 *a) {
    unsigned vertices = a[2], shapes = a[4], mode = a[5];
    enum { ShadeLimit = 256 };
    if (!a[1] || !a[3] || mode > 2 || !vertices || !shapes)
        return error(87);
    if (vertices > ShadeLimit || shapes > ShadeLimit ||
        (!dc->screen && (!dc->bitmap || dc->bitmap->bits == 1)))
        return error(50);
    ShadeVertex v[ShadeLimit];
    unsigned points = mode == 2 ? 3 : 2;
    unsigned index[ShadeLimit][3];
    RasterBox rects[ShadeLimit];
    const u8 *data = access_at(a[1], 16 * vertices, R);
    for (unsigned i = 0; i < vertices; i++, data += 16) {
        v[i].x = decode(data, 4);
        v[i].y = decode(data + 4, 4);
        if (v[i].x < -32768 || v[i].x > 32767 || v[i].y < -32768 || v[i].y > 32767)
            return error(87);
        for (unsigned j = 0; j < 4; j++)
            v[i].c[j] = decode(data + 8 + 2 * j, 2);
    }
    data = access_at(a[3], 4 * shapes * points, R);
    u64 cost = 0;
    RasterBox outer = {32767, 32767, -32768, -32768};
    for (unsigned i = 0; i < shapes; i++) {
        int l = 32767, t = 32767, r = -32768, b = -32768;
        for (unsigned j = 0; j < points; j++, data += 4) {
            unsigned k = decode(data, 4);
            if (k >= vertices)
                return error(87);
            index[i][j] = k;
            if (v[k].x < l)
                l = v[k].x;
            if (v[k].y < t)
                t = v[k].y;
            if (v[k].x > r)
                r = v[k].x;
            if (v[k].y > b)
                b = v[k].y;
        }
        RasterBox *rect = &rects[i];
        if (!raster_clip(dc, rect, l, t, r, b)) {
            *rect = (RasterBox){0};
            continue;
        }
        if (rect->x < outer.x)
            outer.x = rect->x;
        if (rect->y < outer.y)
            outer.y = rect->y;
        if (rect->right > outer.right)
            outer.right = rect->right;
        if (rect->bottom > outer.bottom)
            outer.bottom = rect->bottom;
        cost += (rect->right - rect->x) * (rect->bottom - rect->y);
    }
    if (!cost)
        return 1;
    if (!raster_cost(cost))
        return error(8);
    RasterArea target;
    unsigned offset = 0;
    if (!raster_area(&target, dc, outer, &offset, UsePixels))
        return 0;
    for (unsigned i = 0; i < shapes; i++) {
        if (!rects[i].right)
            continue;
        const ShadeVertex *a = &v[index[i][0]], *b = &v[index[i][1]];
        if (mode == 2)
            shade_triangle(&target, rects[i], a, b, &v[index[i][2]]);
        else
            shade_rect(&target, rects[i], a, b, mode);
    }
    return publish_area(&target);
}
