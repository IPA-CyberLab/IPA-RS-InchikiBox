// Use integer overlap lengths. In units of one destination interval an
// output pixel is 'count' wide and an input pixel is 'extent' wide.
// No host floating point or architecture-specific rounding is involved.
typedef struct {
    int origin, count, extent, reversed;
} ScaleAxis;
typedef struct {
    int start, stop, first, end;
} Footprint;
static Footprint footprint(ScaleAxis a, int i) {
    if (a.reversed)
        i = a.extent - 1 - i;
    int start = i * a.count;
    int stop = start + a.count;
    return (Footprint){start, stop, start / a.extent, (stop + a.extent - 1) / a.extent};
}
// Quantize cumulative coverage, not the individual weights. With
// count <= 32767 the products fit and each complete footprint sums
// to exactly Coverage, also for non-power-of-two source widths.
enum { Coverage = 65536 };
static int covered(ScaleAxis a, Footprint f, int sample) {
    int left = sample * a.extent, right = left + a.extent;
    int begin = left > f.start ? (left - f.start) * Coverage / a.count : 0;
    int end = right < f.stop ? (right - f.start) * Coverage / a.count : Coverage;
    return end - begin;
}
static int axis_index(ScaleAxis a, int i) {
    return a.origin + i;
}
static int point_sample(ScaleAxis a, int i) {
    if (a.reversed)
        i = a.extent - 1 - i;
    int pos = a.count > a.extent ? ((i + 1) * a.count - 1) / a.extent
                                 : ((2 * i + 1) * a.count - 1) / (2 * a.extent);
    return axis_index(a, pos);
}
typedef struct {
    ScaleAxis x, y;
    RasterBox in;
    const RasterArea *source;
} Resample;
static u32 sample_rgb(const Resample *p, int x, int y) {
    if (x < p->in.x || x >= p->in.right || y < p->in.y || y >= p->in.bottom)
        return 0;
    return read_color(p->source, x, y) & 0xffffff;
}
typedef struct {
    int c[3];
} ColorSum;
// Take the intersection in the input coordinate system before rounding
// outwards. Mirroring swaps the output edges. Clipping a paint request
// to a smaller output tile must not change the support of the filter.
typedef struct {
    int begin, end;
} ViewRange;
static ViewRange projected(ScaleAxis a, int start, int stop) {
    int left = (start - a.origin) * a.extent / a.count;
    // An exact trailing boundary contributes the next sample during
    // edge sharpening. Horizontally that sample is black. Vertically
    // the last scan line continues into it.
    int bias = stop < a.origin + a.count && a.count > a.extent;
    int right = ((stop - a.origin) * a.extent + a.count - 1 + bias) / a.count;
    return a.reversed ? (ViewRange){a.extent - right, a.extent - left} : (ViewRange){left, right};
}
static int bounded_sample(ViewRange r, int i) {
    return i < r.begin ? r.begin : i >= r.end ? r.end - 1 : i;
}
#include "descreen.h"
static ColorSum weighted_sample(const Resample *p, int x, int y) {
    ScaleAxis ax = p->x, ay = p->y;
    Footprint u = footprint(ax, x), v = footprint(ay, y);
    ColorSum sum = {{0}};
    for (int j = v.first; j < v.end; j++) {
        int yy = bounded_sample((ViewRange){p->in.y, p->in.bottom}, axis_index(ay, j));
        ColorSum rgb = {{0}};
        for (int i = u.first; i < u.end; i++) {
            int weight = covered(ax, u, i);
            int xx = axis_index(ax, i);
            if (xx < p->in.x)
                xx = p->in.x;
            u32 raw = ax.count > ax.extent && ay.count > ay.extent ? resolve_screen(p, xx, yy)
                                                                   : sample_rgb(p, xx, yy);
            for (unsigned k = 0; k < 3; k++)
                rgb.c[k] += weight * ((raw >> (8 * k)) & 255);
        }
        if (ay.count == ay.extent)
            return rgb;
        int weight = covered(ay, v, j);
        for (unsigned k = 0; k < 3; k++)
            sum.c[k] += weight * ((rgb.c[k] + Coverage / 2) / Coverage);
        // With only one scan line left, the first coverage coefficient
        // is the whole vertical pass.
        if (ay.origin < p->in.y && p->in.bottom - p->in.y == 1)
            break;
    }
    return sum;
}
#include "mixedscale.h"
static void render_half(RasterArea *target, RasterBox out, int dx, int dy, const Resample *p) {
    int w = p->x.extent, h = p->y.extent;
    int sw = p->x.count, sh = p->y.count;
    if (w * h >= sw * sh) {
        for (int y = out.y; y < out.bottom; y++) {
            int yy = point_sample(p->y, y - dy);
            for (int x = out.x; x < out.right; x++)
                write_color(target, x, y, sample_rgb(p, point_sample(p->x, x - dx), yy));
        }
        return;
    }
    if (w > sw || h > sh) {
        mixed_half(target, out, dx, dy, p);
        return;
    }
    ViewRange horizontal = projected(p->x, p->in.x, p->in.right);
    ViewRange vertical = projected(p->y, p->in.y, p->in.bottom);
    if (horizontal.begin || horizontal.end != w || vertical.begin || vertical.end != h) {
        for (int y = out.y; y < out.bottom; y++) {
            int blank = y - dy < vertical.begin || y - dy >= vertical.end;
            for (int x = out.x; x < out.right; x++)
                if (blank || x - dx < horizontal.begin || x - dx >= horizontal.end)
                    write_color(target, x, y, 0);
        }
        if (out.x - dx < horizontal.begin)
            out.x = dx + horizontal.begin;
        if (out.y - dy < vertical.begin)
            out.y = dy + vertical.begin;
        if (out.right - dx > horizontal.end)
            out.right = dx + horizontal.end;
        if (out.bottom - dy > vertical.end)
            out.bottom = dy + vertical.end;
        if (out.x >= out.right || out.y >= out.bottom)
            return;
    }
    // Keep a one-pixel margin. A partial redraw samples the same
    // neighbourhood as the corresponding part of the entire rectangle.
    int left = out.x - dx, top = out.y - dy;
    int right = out.right - dx, bottom = out.bottom - dy;
    int unit = Coverage;
    int gain = sw == w || sh == h ? 4 : 8;
    ColorSum lines[3][2048 + 2];
    for (int i = top - 1; i <= bottom; i++) {
        int y = bounded_sample(vertical, i);
        ColorSum *row = lines[(i + 1) % 3];
        for (int k = left - 1; k <= right; k++) {
            int x = bounded_sample(horizontal, k);
            row[k - left + 1] = weighted_sample(p, x, y);
        }
        if (i <= top)
            continue;
        const ColorSum *prev = lines[(i + 2) % 3], *middle = lines[i % 3];
        for (int x = left; x < right; x++) {
            int col = x - left + 1;
            u32 pixel = 0;
            for (unsigned c = 0; c < 3; c++) {
                int cur = middle[col].c[c];
                int correction = 0;
                if (sw != w)
                    correction += 2 * cur - middle[col - 1].c[c] - middle[col + 1].c[c];
                if (sh != h)
                    correction += 2 * cur - prev[col].c[c] - row[col].c[c];
                int result = (gain * cur + correction) / (gain * unit);
                pixel |= (u32)(result < 0 ? 0 : result > 255 ? 255 : result) << (8 * c);
            }
            write_color(target, x + dx, i - 1 + dy, pixel);
        }
    }
}
