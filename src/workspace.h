// Only the broker owns the desktop. Published client images stay in
// independent slots even if their screen rectangles overlap completely.
static u8 *workspace_pixels;
// Cache only horizontal runs of the immutable background at both
// heights. No guest pixel can enter the table or affect its capacity.
enum { SkyLimit = 80 };
typedef struct {
    u16 end;
    u8 r, g, b;
} SkyRun;
static SkyRun (*sky)[SkyLimit];
// The two supported hosts are little endian. Store eight RGB pixels
// with three unaligned-safe writes, keeping each write inside its span.
static void sky_span(u8 *p, unsigned pixels, const SkyRun *span) {
    u32 rgb = (u32)span->r | (u32)span->g << 8 | (u32)span->b << 16;
    if (pixels >= 8) {
        u64 a = rgb * 0x0001000001000001ull;
        u64 eight[3] = {a, (a << 8) | (rgb >> 16), (a << 16) | (rgb >> 8)};
        do {
            __builtin_memcpy(p, eight, 24);
            p += 24;
            pixels -= 8;
        } while (pixels >= 8);
        if (pixels)
            __builtin_memcpy(p - (8 - pixels) * 3, eight, 24);
    } else {
        for (; pixels; pixels--, p += 3)
            __builtin_memcpy(p, &rgb, 3);
    }
}
static void background_row(u8 *p, unsigned y) {
    unsigned x = 0;
    for (const SkyRun *span = sky[y]; x < MaxSurfaceWidth; span++) {
        sky_span(p + 3 * x, span->end - x, span);
        x = span->end;
    }
}
static unsigned presented[Clients];
static int no_foreground;       // non-interactive session, no foreground permission
static unsigned keyboard_owner; // one-based, unlike the always-defined Z order
// Only the broker can grant a newly launched child its first activation.
// This is separate from the short-lived permission for a pointer press.
static unsigned child_foreground; // a child slot, zero means no grant
// Finish a button transition or a complete shortcut before hit-testing
// the next record. WM_LBUTTONDOWN can change capture and a new foreground
// window can interrupt a partially delivered chord. Each wait is bounded
// and the broker keeps servicing all workers, including clipboard RPCs.
static struct {
    u64 until;
    unsigned owner, index, delivered, press;
} input_wait;
static int defer_input_at(u64 now, u64 *limit) {
    if (!input_wait.owner)
        return 0;
    if (now >= input_wait.until) {
        input_wait.owner = 0;
        return 0;
    }
    if (input_wait.until < *limit)
        *limit = input_wait.until;
    return 1;
}
static int defer_input(u64 *limit) {
    return input_wait.owner && defer_input_at(monotonic(), limit);
}
static void input_done(unsigned slot) {
    if (input_wait.owner == slot + 1 && input_wait.delivered)
        input_wait.owner = 0;
}
static unsigned foreground(void) {
    if (keyboard_owner && popup_shown[keyboard_owner - 1] && !popup_disabled[keyboard_owner - 1])
        return keyboard_owner - 1;
    for (unsigned j = 0; j < Clients; j++) {
        unsigned i = popup_order[j];
        if (popup_shown[i] && !popup_disabled[i])
            return i;
    }
    return Clients;
}
static void workspace_setup(void) {
    if (!wide_screen)
        fail("workspace display size", Width);
    sky = (SkyRun(*)[SkyLimit])reserve(Height * sizeof *sky);
    workspace_pixels = reserve(RgbLength);
    // Original blue-green sky and distant ridges, generated once per session.
    for (int y = 0; y < Height; y++) {
        unsigned count = 0;
        for (int x = 0; x < Tiles * Width; x++) {
            int rise = Height - y, light = (2 * Width - x) * 40 / (2 * Width);
            int r = 20 + rise * 59 / Height + light, g = 47 + rise * 88 / Height + light,
                b = 69 + rise * 93 / Height + light;
            int dx = x - 896, dy = y - (tall_screen ? 102 : 54);
            if (dx * dx + dy * dy <= 31 * 31) {
                r = 252;
                g = 211;
                b = 156;
            }
            for (int layer = 0; layer < 3; layer++) {
                int u = (x + 71 * layer) % (360 - 44 * layer);
                if (u > 180 - 22 * layer)
                    u = 360 - 44 * layer - u;
                int v = (x + 39 * layer) % 660;
                if (v > 330)
                    v = 660 - v;
                if (y * MaxHeight > (78 + 75 * layer + u / 2 + v / 4) * Height) {
                    r = 48 - 11 * layer + rise / 24;
                    g = 103 - 22 * layer + rise / 16;
                    b = 132 - 26 * layer + rise / 12;
                }
            }
            SkyRun *row = sky[y];
            if (count && row[count - 1].r == r && row[count - 1].g == g && row[count - 1].b == b)
                row[count - 1].end++;
            else {
                if (count == SkyLimit)
                    fail("wallpaper run limit", y);
                row[count++] = (SkyRun){x + 1, r, g, b};
            }
        }
    }
}
enum { ShadowSide = 10, ShadowTop = 6, ShadowBottom = 14 };
// Blending two translucent shadows rounds each channel twice. If only
// shadows meet, draw the left/top one first regardless of startup timing.
// Never exchange windows where a client's pixels could cover or darken
// the other body. Hit testing and focus still use the true Z order.
static int independent_before(PopupBox a, PopupBox b) {
    if (a.x > b.x || (a.x == b.x && a.y >= b.y))
        return 0;
    return a.x + (int)a.w + ShadowSide <= b.x || a.y + (int)a.h + ShadowBottom <= b.y ||
           b.y + (int)b.h + ShadowBottom <= a.y;
}
static unsigned draw_order(unsigned *out) {
    unsigned count = 0;
    for (unsigned j = Clients; j; j--) {
        unsigned owner = popup_order[j - 1];
        if ((!popup_shown[owner] || !presented[owner]) && !modal_shield[owner].w)
            continue;
        unsigned at = count++;
        while (at && !modal_shield[owner].w && !modal_shield[out[at - 1]].w &&
               independent_before(popup_boxes[owner], popup_boxes[out[at - 1]])) {
            out[at] = out[at - 1];
            at--;
        }
        out[at] = owner;
    }
    return count;
}
#include "titlebar.h"
#include "menuview.h"
#include "barview.h"
#include "trayview.h"
#include "caretview.h"
// All backing memory and decorations remain private to the broker.
// The saved pixels point into this owner's original visible bank.
typedef struct {
    PopupBox box;
    FrameStyle style;
    unsigned state, stride, dimmed, shown, presented;
    u8 *pixels;
    TitleRun title;
    MenuLabels bar;
    PublishedCaret caret;
} OwnerSurface;
static OwnerSurface backgrounds[Clients];
static void overlay_surface(u8 *line, int row, unsigned owner, OwnerSurface *saved) {
    PopupBox box = saved ? saved->box : popup_boxes[owner];
    FrameStyle f = saved ? saved->style : popup_styles[owner];
    int x = box.x, y = box.y, r = x + (int)box.w, b = y + (int)box.h;
    int left = x > 0 ? x : 0, right = r < Tiles * Width ? r : Tiles * Width;
    int top = y > 0 ? y : 0, bottom = b < Height ? b : Height;
    if (left >= right || top >= bottom)
        return;
    // The shadow belongs to the desktop. Never touch a client's pixel data.
    int x0 = x > ShadowSide ? x - ShadowSide : 0;
    int x1 = r + ShadowSide < Tiles * Width ? r + ShadowSide : Tiles * Width;
    int y0 = y > ShadowTop ? y - ShadowTop : 0;
    int y1 = b + ShadowBottom < Height ? b + ShadowBottom : Height;
    if (row >= y0 && row < y1) {
        int dy = row < y + 4 ? y + 4 - row : row >= b + 4 ? row - b - 3 : 0;
        for (int col = x0; col < x1; col++) {
            if (row >= top && row < bottom && col == left) {
                col = right - 1;
                continue;
            }
            int dx = col < x ? x - col : col >= r ? col - r + 1 : 0;
            int light = 256 - (11 - dx) * (11 - dy);
            u8 *p = line + col * 3;
            for (int i = 0; i < 3; i++)
                p[i] = (p[i] * light) >> 8;
        }
    }
    if (row < top || row >= bottom)
        return;
    if (framed_style(f))
        decorate(line, row, left, right, box, f, !saved && keyboard_owner == owner + 1,
                 saved ? saved->state : popup_state[owner],
                 saved ? saved->dimmed : close_dimmed[owner],
                 saved ? &saved->title : titles + owner);
    PopupBox client = client_box(box, f);
    if (f.bar)
        draw_bar(line, row, owner, client, saved ? &saved->bar : window_bars + owner, !saved);
    if ((unsigned)(row - client.y) >= client.h)
        return;
    int end = client.x + (int)client.w;
    if (left < client.x)
        left = client.x;
    if (right > end)
        right = end;
    if (left < right) {
        unsigned x = left - client.x, y = row - client.y;
        const u8 *src = saved ? saved->pixels + saved->stride * y + 3 * x
                              : surface_at(frames->visible, owner, x, y);
        memcpy(line + 3 * left, src, 3 * (right - left));
        if (!saved)
            overlay_caret(line, client, row, left, right, &published_carets[owner].drawn);
    }
}
static void overlay(u8 *line, int row, unsigned owner) {
    if (modal_shield[owner].w)
        overlay_surface(line, row, owner, backgrounds + owner);
    if (popup_shown[owner] && presented[owner])
        overlay_surface(line, row, owner, 0);
}
// The compositor already owns the exact pixels sent in the next frame.
// Keep only their ranges until synchronous output. Never sample a worker's
// unfinished surface here, even when another window overlaps the changed row.
static RowSpan changed_rows[TallHeight];
static unsigned changed_count;
static unsigned compose_rows(const u8 *dirty) {
    changed_count = 0;
    // One scanline of scratch, regardless of the number of changed pixels.
    // In row mode workspace_pixels also serves as the last transmitted image.
    u8 line[RowWidth * 2];
    unsigned order[Clients], count = draw_order(order);
    unsigned size = RowHeader;
    for (int y = 0; y < Height; y++) {
        if (dirty && !dirty[y])
            continue;
        u8 *shown = pixel_at(workspace_pixels, 0, y);
        u8 *p = row_stream ? line : shown;
        background_row(p, y);
        for (unsigned j = 0; j < count; j++)
            overlay(p, y, order[j]);
        tray_overlay(p, y);
        draw_drop(p, y);
        menu_overlay(p, y);
        if (row_stream) {
            unsigned bytes = update_row(changed_rows + changed_count, y, 2 * RowBlocks, shown, p);
            size += bytes;
            changed_count += bytes != 0;
        }
    }
    return size;
}
static unsigned compose(void) {
    return compose_rows(0);
}
// First display and all geometry, visibility and Z-order changes use a
// full composition, including shadows and the uncovered wallpaper. A
// content-only change can affect only the translated client scanlines.
static unsigned publish_workspace(unsigned owner) {
    u8 dirty[TallHeight] = {0};
    PopupBox box = popup_client(owner);
    int initial = !presented[owner];
    unsigned bytes = surface_stride(owner);
    for (unsigned y = 0; y < box.h; y++) {
        if (!initial && !frames->touched[owner][y])
            continue;
        frames->touched[owner][y] = 0;
        u8 *shown = surface_at(frames->visible, owner, 0, y);
        const u8 *drawn = surface_at(frames->painted, owner, 0, y);
        unsigned start = 0;
        while (start < bytes && same_block(shown + start, drawn + start))
            start += 16;
        if (start == bytes)
            continue;
        memcpy(shown + start, drawn + start, bytes - start);
        int screen = box.y + (int)y;
        if (popup_shown[owner] && y < box.h && screen >= 0 && screen < Height)
            dirty[screen] = 1;
    }
    presented[owner] = 1;
    return initial ? compose() : compose_rows(dirty);
}
// The single writer emits one length-prefixed packet. The reader still
// validates all rows before applying any part of it. A short write stops
// the session. Eight rows of scratch suffice even on a full refresh.
enum { WorkspaceChunk = RowHeader + 8 * (4 + RowWidth * 2) };
typedef int (*RowSink)(u8 *, unsigned);
static int stream_workspace(unsigned size, u32 serial, RowSink emit) {
    if (size < RowHeader || size > ActiveScreenLimit)
        return 0;
    u8 wire[WorkspaceChunk];
    finish_rows(wire, size, serial, ActiveScreenRows);
    unsigned pending = RowHeader, total = 0;
    for (unsigned i = 0; i < changed_count; i++) {
        RowSpan span = changed_rows[i];
        unsigned length = 4 + 16u * (span.hi - span.lo);
        if (pending + length > sizeof wire) {
            if (!emit(wire, pending))
                return 0;
            total += pending;
            pending = 0;
        }
        pending += serialize_row(wire + pending, span, pixel_at(workspace_pixels, 0, span.y));
    }
    return total + pending == size && emit(wire, pending);
}
static int write_screen_rows(u8 *bytes, unsigned length) {
    return exact(Write, 1, bytes, length);
}
static void output_workspace(unsigned size) {
    if (row_stream) {
        if (!stream_workspace(size, ++frame_serial, write_screen_rows))
            fail("workspace update", frame_serial);
        return;
    }
    if (!exact(Write, 1, (void *)ppm_header(), PpmHeader) ||
        !exact(Write, 1, workspace_pixels, RgbLength))
        fail("workspace stream", frame_serial);
    frame_serial++;
}
static void send_workspace(void) {
    output_workspace(compose());
}
// The caller has already checked the desk owner against the pipe slot.
static u32 update_caret(unsigned owner, Message *m, unsigned n) {
    if (m->a > (CaretShown | CaretGray) || m->c || m->view || (!n && (m->a || m->b)) ||
        (n && n != (m->b ? 2 : 1) * CaretBytes))
        return 87;
    PublishedCaret next = {0};
    if (n) {
        CaretBox logical = unpack_caret(m->data, m->a);
        long width = (long)logical.right - logical.left,
             height = (long)logical.bottom - logical.top;
        if (width <= 0 || height <= 0 || width > 0x7fffffff || height > 0x7fffffff)
            return 87;
        next.logical = next.drawn = logical;
        if (m->b) {
            // Descendants are worker-local. Only an HWND in this pipe's
            // partition can be reported as the child owning the caret.
            u32 id = m->b - ChildBase;
            if (id >= ChildSpan || id / ChildLimit % ClientLimit != owner)
                return 5;
            CaretBox projected = unpack_caret(m->data + CaretBytes, m->a);
            long w = (long)projected.right - projected.left;
            long h = (long)projected.bottom - projected.top;
            if (!projected.left && !projected.right && !projected.top && !projected.bottom)
                projected.flags = 0;
            else if (w <= 0 || h <= 0 || w > width || h > height)
                return 87;
            next.drawn = projected;
            next.child = m->b;
        }
    }
    if (desktop && !workspace)
        return 50;
    CaretBox old = published_carets[owner].drawn;
    published_carets[owner] = next;
    if (workspace && presented[owner] && popup_shown[owner]) {
        u8 dirty[TallHeight] = {0};
        PopupBox client = popup_client(owner);
        unsigned rows = caret_rows(dirty, client, &old);
        rows += caret_rows(dirty, client, &next.drawn);
        if (rows)
            output_workspace(compose_rows(dirty));
    }
    m->value = 1;
    return 0;
}
