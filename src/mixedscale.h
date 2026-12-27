// Mixed enlargement and contraction use separate passes. Run in the
// direction of contraction first. A quarter-strength edge correction
// clamps each component independently before interpolation.
static int scale_byte(int n) {
    return n < 0 ? 0 : n > 255 ? 255 : n;
}
static int scale_edge(int a, int b, int c) {
    return scale_byte((6 * b - a - c) >> 2);
}
static int plane_coord(int i, int count) {
    return i < 0 ? 0 : i >= count ? count - 1 : i;
}
static ColorSum contracted(const Resample *p, ScaleAxis drop, int i, int at, int vertical) {
    Footprint f = footprint(drop, plane_coord(at, drop.extent));
    ColorSum sum = {{0}};
    for (int j = f.first; j < f.end; j++) {
        int pos = axis_index(drop, j);
        u32 raw = vertical ? sample_rgb(p, pos, i) : sample_rgb(p, i, pos);
        int weight = covered(drop, f, j);
        for (unsigned c = 0; c < 3; c++)
            sum.c[c] += weight * ((raw >> (8 * c)) & 255);
    }
    return sum;
}
static u32 filtered_component(u32 a, u32 b, u32 c) {
    u32 v = 0;
    for (unsigned s = 0; s < 24; s += 8)
        v |= (u32)scale_edge((a >> s) & 255, (b >> s) & 255, (c >> s) & 255) << s;
    return v;
}
// In the mixed case an upward tent extends as far as one original
// pixel in both directions. The normalized shape is our model fitted
// to black-box line images. No floating-point state is shared with a PE.
enum { MaxTaps = 1024, WeightOne = 1 << 26, SpreadOne = 1 << 24 };
static int expansion_taps(ScaleAxis a) {
    return (a.extent - 1) / a.count;
}
// Use exponents 1/sqrt(2) and sqrt(2) on the two halves of a tent.
// Evaluate x^a by the binomial series in Q26 on [1/2, 1).
// 94906266 / WeightOne = sqrt(2) and 25180201 / WeightOne = 2^-sqrt(2).
static long tent_power(long x, long exponent) {
    long factor = WeightOne;
    while (x < WeightOne / 2) {
        x *= 2;
        factor = factor * 25180201 / WeightOne;
    }
    long term = WeightOne, result = WeightOne;
    for (int i = 1; i <= 16 && term; i++) {
        term = (term * ((i - 1L) * WeightOne - exponent) / (i * WeightOne)) * (WeightOne - x) /
               WeightOne;
        result += term;
    }
    return result * factor / WeightOne;
}
static long tent_weight(int distance, int width) {
    long x = (long)(width - distance) * WeightOne / width;
    if (2 * distance == width)
        return WeightOne / 2;
    return tent_power(x, 2 * distance < width ? 47453133 : 94906266);
}
static void spread_weights(ScaleAxis a, int taps, int weights[MaxTaps]) {
    long total = WeightOne;
    for (int k = 0; k < taps; k++) {
        weights[k] = tent_weight((k + 1) * a.count, a.extent);
        total += 2L * weights[k];
    }
    for (int k = 0; k < taps; k++)
        weights[k] = ((long)weights[k] * SpreadOne + total / 2) / total;
}
static void mixed_half(RasterArea *target, RasterBox out, int dx, int dy, const Resample *p) {
    int vertical = p->y.extent > p->y.count;
    ScaleAxis grow = vertical ? p->y : p->x, drop = vertical ? p->x : p->y;
    int first = vertical ? out.y - dy : out.x - dx,
        end = vertical ? out.bottom - dy : out.right - dx;
    int top = vertical ? out.x - dx : out.y - dy,
        bottom = vertical ? out.right - dx : out.bottom - dy;
    int reversed = grow.reversed;
    if (reversed) {
        int saved = first;
        first = grow.extent - end;
        end = grow.extent - saved;
        grow.reversed = 0;
    }
    int taps = expansion_taps(grow);
    int weights[MaxTaps];
    spread_weights(grow, taps, weights);
    int lo = footprint(grow, plane_coord(first - taps, grow.extent)).first;
    int hi = footprint(grow, plane_coord(end - 1 + taps, grow.extent)).end;
    // Each expanded pixel overlaps at most two input cells. The source
    // of the clipped line is bounded by the output strip plus one.
    enum { Span = 2048 + 2 * MaxTaps };
    u32 values[Span + 3], ink[Span + 1];
    ColorSum expanded[Span];
    for (int row = top; row < bottom; row++) {
        for (int i = lo - 1; i <= hi; i++) {
            int pos = axis_index(grow, plane_coord(i, grow.count));
            ColorSum a = contracted(p, drop, pos, row - 1, vertical);
            ColorSum b = contracted(p, drop, pos, row, vertical);
            ColorSum c = contracted(p, drop, pos, row + 1, vertical);
            u32 raw = 0;
            for (unsigned k = 0; k < 3; k++)
                raw |= (u32)scale_byte((6 * b.c[k] - a.c[k] - c.c[k]) / (4 * Coverage)) << (8 * k);
            values[i - lo + 1] = raw;
        }
        for (int i = 0; i < hi - lo; i++)
            ink[i] = filtered_component(values[i], values[i + 1], values[i + 2]);
        for (int x = first - taps; x < end + taps; x++) {
            Footprint f = footprint(grow, plane_coord(x, grow.extent));
            ColorSum sum = {{0}};
            for (int i = f.first; i < f.end; i++) {
                u32 color = ink[i - lo];
                int weight = covered(grow, f, i);
                for (unsigned k = 0; k < 3; k++)
                    sum.c[k] += weight * ((color >> (8 * k)) & 255);
            }
            expanded[x - first + taps] = sum;
        }
        for (int x = first; x < end; x++) {
            int at = x - first + taps;
            u32 raw = 0;
            for (unsigned k = 0; k < 3; k++) {
                long n = expanded[at].c[k];
                long accum = n * SpreadOne;
                for (int i = 1; i <= taps; i++) {
                    long diff = expanded[at - i].c[k] + expanded[at + i].c[k] - 2 * n;
                    accum += diff * weights[i - 1];
                }
                long color = (accum + (1L << 39)) >> 40;
                raw |= (u32)color << (8 * k);
            }
            int xx = reversed ? grow.extent - 1 - x : x;
            write_color(target, dx + (vertical ? row : xx), dy + (vertical ? xx : row), raw);
        }
    }
}
