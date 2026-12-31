#include "rasterarea.h"
#include "halftone.h"
typedef struct {
    int first, end;
} Samples;
// Sample pixel centers. When a mode combines pixels, also retain the
// source cells which would otherwise be discarded during contraction.
static Samples sample_range(int at, int out, int count, int combine, int reverse) {
    int pos = ((2 * at + 1) * count) / (2 * out);
    int first = pos;
    if (combine && count > out)
        first = at ? ((2 * at - 1) * count) / (2 * out) + 1 : 0;
    if (reverse)
        return (Samples){count - 1 - pos, count - first};
    return (Samples){first, pos + 1};
}
static u32 blend_color(u32 src, u32 dst, u32 blend) {
    unsigned opacity = blend >> 16 & 255;
    unsigned alpha = (blend >> 24) ? src >> 24 : 255;
    unsigned inverse = 255 - (alpha * opacity + 127) / 255;
    u32 color = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
        unsigned s = (src >> shift) & 255, d = (dst >> shift) & 255;
        unsigned t = (blend >> 24) ? (s * opacity + 127) / 255 + (d * inverse + 127) / 255
                                   : (s * opacity + d * inverse + 127) / 255;
        color |= (t > 255 ? 255 : t) << shift;
    }
    return color;
}
static int overlap_rect(long x, long y, int w, int h, long u, long v, int a, int b) {
    return x < u + a && y < v + b && u < x + w && v < y + h;
}
// A one-pixel extension is copied in pieces. The trailing column,
// row and corner see earlier writes on an overlapping memory DC.
static void extend_bitmap(ContextDC *dc, long dx, long dy, int w, int h, long sx, long sy, int sw,
                          int sh, unsigned op, u32 pattern) {
    unsigned width = raster_width(dc), height = raster_height(dc);
    for (int j = 0; j <= (h > sh); j++)
        for (int i = 0; i <= (w > sw); i++) {
            Blit r;
            if (clip_transfer(&r, dx + i * sw, dy + j * sh, i ? 1 : (w < sw ? w : sw),
                              j ? 1 : (h < sh ? h : sh), sx + i * (sw - 1), sy + j * (sh - 1),
                              width, height, width, height) > 0)
                memory_blt(dc, dc, &r, op, pattern);
        }
}
static u64 scaled_transfer(unsigned id, ContextDC *dst, const u64 *a, const RasterArea *input) {
    int alpha = id == ApiAlphaBlend || id == ApiGdiAlphaBlend;
    int key = id == ApiTransparentBlt || id == ApiGdiTransparentBlt;
    u32 argument = a[10], op = alpha || key ? 0xcc : argument >> 16;
    if (op > 255 || (alpha && ((argument & 255) || argument >> 24 > 1)))
        return error(87);
    ContextDC *src = input ? input->dc : needs_source(op) ? dc_by_id(a[5]) : 0;
    if (!src && needs_source(op))
        return alpha ? 0 : error(InvalidHandle);
    if ((!dst->bitmap && !dst->screen) || (src && !src->screen && !src->bitmap))
        return error(50);
    if (src && src->screen) {
        if (running != window.owner)
            return error(5);
        if (dst->screen && dst != src)
            return error(50);
    }
    if ((src && src->bitmap && src->bitmap->bits == 1) || (dst->bitmap && dst->bitmap->bits == 1))
        return error(50);
    if (alpha && argument >> 24 && (!src->bitmap || src->bitmap->bits != 32))
        return error(87);
    const ColorBrush *brush = brush_by_id(dst->brush);
    if (needs_pattern(op) && (!brush || brush->hollow))
        return error(50);
    u32 pattern = brush ? reverse_rgb(brush->value) : 0;
    long dx = (int)a[1], dy = (int)a[2], sx = (int)a[6], sy = (int)a[7];
    int w = a[3], h = a[4], sw = a[8], sh = a[9];
    if (w > 32767 || h > 32767 || sw > 32767 || sh > 32767 || w < -32767 || h < -32767 ||
        sw < -32767 || sh < -32767)
        return error(87);
    if (key && (w <= 0 || h <= 0 || sw <= 0 || sh <= 0))
        return 0;
    if (alpha && (w < 0 || h < 0 || sw < 0 || sh < 0))
        return error(87);
    if (!w || !h || (src && (!sw || !sh)))
        return 1;
    int flipx = (w < 0) != (sw < 0), flipy = (h < 0) != (sh < 0);
    if (w < 0) {
        dx += w + 1;
        w = -w;
    }
    if (h < 0) {
        dy += h + 1;
        h = -h;
    }
    if (sw < 0) {
        sx += sw + 1;
        sw = -sw;
    }
    if (sh < 0) {
        sy += sh + 1;
        sh = -sh;
    }
    int overlap = dst == src && overlap_rect(dx, dy, w, h, sx, sy, sw, sh);
    if (((alpha && overlap) ||
         ((alpha || key) &&
          (sx < 0 || sy < 0 || sx + sw > raster_width(src) || sy + sh > raster_height(src)))))
        return error(87);
    RasterBox out, in = {0};
    if (!raster_clip(dst, &out, dx, dy, dx + w, dy + h))
        return 1;
    if (src && !raster_clip(src, &in, sx, sy, sx + sw, sy + sh))
        return 1;
    if (src && src->screen &&
        (in.x != sx || in.y != sy || in.right != sx + sw || in.bottom != sy + sh))
        return error(87);
    unsigned mode = alpha || key || !src || id == ApiSetDIBitsToDevice ? 3 : dst->stretch;
    if (mode < 1 || mode > 4 || (mode == 4 && op != 0xcc))
        return error(50);
    int adjacent = mode != 4 && (!alpha || argument >> 16 == 255) && !key && src && !flipx &&
                   !flipy && w >= sw - 1 && w <= sw + 1 && h >= sh - 1 && h <= sh + 1;
    unsigned cols = out.right - out.x, rows = out.bottom - out.y;
    u64 cost = cols * rows;
    if (src) {
        unsigned nx = mode < 3 && sw > w ? (sw + w - 1) / w : 1;
        unsigned ny = mode < 3 && sh > h ? (sh + h - 1) / h : 1;
        if (mode == 4) {
            nx = (sw + w - 1) / w + 1;
            ny = (sh + h - 1) / h + 1;
            if (w * h >= sw * sh)
                cost += cols * rows;
            else if (w > sw || h > sh) {
                int vertical = h > sh;
                unsigned taps = vertical ? (h - 1) / sh : (w - 1) / sw;
                if (taps > MaxTaps)
                    return error(8);
                unsigned lines = vertical ? cols : rows, width = vertical ? rows : cols;
                cost += (u64)(width + 2 * taps + 3) * lines * (3 * (nx + ny) + 6) +
                        (u64)taps * (cols * rows + 64);
            } else
                cost +=
                    (u64)(cols + 2) * (rows + 2) * ((u64)nx * ny * (w < sw && h < sh ? 9 : 1) + 5);
        } else
            cost += (u64)cols * nx * rows * ny;
        if (overlap || src->screen)
            cost += (u64)(in.right - in.x) * (in.bottom - in.y);
    }
    if (!raster_cost(cost))
        return error(8);
    if (overlap && adjacent && !dst->screen && sx == in.x && sy == in.y && sx + sw == in.right &&
        sy + sh == in.bottom) {
        extend_bitmap(dst, dx, dy, w, h, sx, sy, sw, sh, op, pattern);
        return 1;
    }
    unsigned cursor = 0;
    RasterArea source, target;
    if (input)
        source = *input;
    else if (src && !raster_area(&source, src, in, &cursor, overlap ? SnapshotPixels : UsePixels))
        return 0;
    int copy = op == 0xcc && !alpha && !key;
    int complete =
        copy &&
        (mode == 4 || (in.x == sx && in.y == sy && sx + sw == in.right && sy + sh == in.bottom));
    if (!raster_area(&target, dst, out, &cursor, complete ? ReplacePixels : UsePixels))
        return 0;
    if (mode == 4) {
        Resample p = {{sx, sw, w, flipx}, {sy, sh, h, flipy}, in, &source};
        render_half(&target, out, dx, dy, &p);
        return publish_area(&target);
    }
    u32 transparent = reverse_rgb(argument);
    for (int y = out.y; y < out.bottom; y++) {
        int row = y - dy < sh ? y - dy : sh - 1;
        Samples v =
            adjacent ? (Samples){row, row + 1} : sample_range(y - dy, h, sh, mode < 3, flipy);
        for (int x = out.x; x < out.right; x++) {
            u32 s = 0;
            if (src) {
                int col = x - dx < sw ? x - dx : sw - 1;
                Samples u = adjacent ? (Samples){col, col + 1}
                                     : sample_range(x - dx, w, sw, mode < 3, flipx);
                if (sx + u.first < in.x || sx + u.end > in.right || sy + v.first < in.y ||
                    sy + v.end > in.bottom)
                    continue;
                s = mode == 1 ? 0xffffffffu : 0;
                for (int j = v.first; j < v.end; j++)
                    for (int i = u.first; i < u.end; i++) {
                        u32 raw = read_color(&source, sx + i, sy + j);
                        if (mode == 1)
                            s &= raw;
                        else
                            s |= raw;
                    }
            }
            if (copy) {
                write_color(&target, x, y, s);
                continue;
            }
            if (key) {
                s &= 0xffffff;
                if (s == transparent)
                    continue;
            }
            if (alpha && source.bits->bits == 24 && ((argument >> 16) & 255) != 255)
                s |= 0xff000000;
            u32 old = read_color(&target, x, y);
            write_color(&target, x, y,
                        alpha ? blend_color(s, old, argument) : apply_rop(op, pattern, s, old));
        }
    }
    return publish_area(&target);
}
