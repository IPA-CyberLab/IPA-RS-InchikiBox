// Suppress alternating pixels during two-axis reduction. All decisions
// use the original RGB neighbourhood. Only the current pixel's result
// accumulates in scan order, so a clipped draw needs no temporary DIB.
static int screen_light(u32 rgb) {
    return 299 * (rgb >> 16) + 587 * (rgb >> 8 & 255) + 114 * (rgb & 255);
}
static int screen_column(const Resample *p, int x, int y, int v, u32 a, u32 b) {
    return x < p->in.x || x >= p->in.right ||
           (sample_rgb(p, x, y) == a && sample_rgb(p, x, v) == b);
}
static int screen_row(const Resample *p, int y, int x, int u, u32 a, u32 b) {
    return y < p->in.y || y >= p->in.bottom ||
           (sample_rgb(p, x, y) == a && sample_rgb(p, u, y) == b);
}
static u32 resolve_screen(const Resample *p, int x, int y) {
    u32 a = sample_rgb(p, x, y);
    if (x >= p->in.right || p->in.right - p->in.x < 2 || p->in.bottom - p->in.y < 2)
        return a;
    u32 result = a;
    for (int dy = -1; dy <= 1; dy += 2) {
        int v = y + dy;
        if (v < p->in.y || v >= p->in.bottom)
            continue;
        u32 b = sample_rgb(p, x, v);
        if (b == a)
            continue;
        for (int dx = -1; dx <= 1; dx += 2) {
            int u = x + dx;
            if (u < p->in.x || u >= p->in.right || sample_rgb(p, u, y) != b ||
                sample_rgb(p, u, v) != a)
                continue;
            // A run extending to both sides of the pair converges to
            // its mean. The edge of the source can end such a run.
            int xx = u + dx, yy = v + dy;
            if ((p->in.right - p->in.x > 2 && screen_column(p, x - dx, y, v, b, a) &&
                 screen_column(p, xx, y, v, a, b)) ||
                (p->in.bottom - p->in.y > 2 && screen_row(p, y - dy, x, u, b, a) &&
                 screen_row(p, yy, x, u, a, b))) {
                result = (a | b) - (((a ^ b) & 0xfefefe) >> 1);
                continue;
            }
            // At a broken run soften the lighter diagonal towards
            // its axial neighbours. Replicate the original value
            // wherever the next neighbour is outside the source.
            if (screen_light(a) <= screen_light(b))
                continue;
            u32 c = xx < p->in.x || xx >= p->in.right ? a : sample_rgb(p, xx, y);
            u32 d = yy < p->in.y || yy >= p->in.bottom ? a : sample_rgb(p, x, yy);
            u32 next = 0;
            for (unsigned k = 0; k < 24; k += 8) {
                u32 sum = 12 * ((result >> k) & 255) + 2 * ((b >> k) & 255) + ((c >> k) & 255) +
                          ((d >> k) & 255);
                next |= ((sum + 8) / 16) << k;
            }
            result = next;
        }
    }
    return result;
}
