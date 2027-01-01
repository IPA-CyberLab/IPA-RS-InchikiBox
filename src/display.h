// Per-process surfaces with a separate, fixed two-tile output format.
enum { QueueLength = 64 };
#include "region.h"
#include "raster.h"
#include "rows.h"
static int desktop;
#include "box.h"
#include "paintarea.h"
static int row_stream;
static u8 *row_packet;
static u32 frame_serial;
enum { PlaneBytes = MaxHeight * MaxSurfaceWidth * 3 };
typedef struct {
    unsigned stride[Clients];
    unsigned modal[Clients];
    u64 saved_views[Clients];
    RegionPool regions;
    u8 touched[Clients][MaxMonitorHeight];
    u64 open_views[Clients];
    PaintArea views[Clients][ChildLimit + 1];
    // Broker-only mappings, fixed before entering seccomp.
    u8 *painted, *visible;
    unsigned owners, plane_bytes, pixel_bytes;
} Framebuffer;
static Framebuffer *frames;
enum { PixelBudget = 2 * ClientLimit * PlaneBytes };
static RegionPool *region_pool(void) {
    return &frames->regions;
}
_Static_assert(Tiles == 2 && ClientLimit == 2 * Tiles, "two pairs of surfaces");
static u8 *pixel_at(u8 *base, unsigned x, unsigned y) {
    return base + 3 * (y * Tiles * Width + x);
}
// A workspace gives each owner its own plane. Pack small popups tightly
// to keep unused pages cold. Fixed desktops retain the wire layout.
static unsigned surface_stride(unsigned owner) {
    return frames->stride[owner] ? frames->stride[owner] : (unsigned)Width * 3;
}
static unsigned offscreen_bytes(void) {
    // Independent of the wire format and of launcher initialization order.
    return ((ScreenWidth + 31) & ~31) * 3 * ScreenHeight;
}
// Fixed desktops use one two-tile image per bank. A workspace has one
// full plane per admitted process. A headless client never publishes and
// needs only its own drawing plane within the original shared byte cap.
static void setup_planes(unsigned count) {
    if (!count || count > ClientLimit)
        fail("invalid framebuffer owners", count);
    unsigned bank;
    frames->owners = count;
    if (headless) {
        unsigned bytes = offscreen_bytes();
        if (bytes > PixelBudget / count)
            fail("offscreen plane exceeds pixel budget", count);
        frames->plane_bytes = bytes;
        bank = bytes * count;
    } else if (workspace) {
        frames->plane_bytes = offscreen_bytes();
        if (ScreenWidth > MaxSurfaceWidth || ScreenHeight > TallHeight)
            fail("invalid workspace dimensions", count);
        bank = frames->plane_bytes * count;
    } else {
        if (count != Tiles)
            fail("fixed desktop requires two tiles", count);
        frames->plane_bytes = 0;
        bank = RgbLength;
    }
    frames->pixel_bytes = headless ? bank : 2 * bank;
    frames->painted = reserve(frames->pixel_bytes);
    frames->visible = frames->painted + (headless ? 0 : bank);
}
// During an owned dialog the visible bank belongs to the disabled
// owner. Split its drawing bank into two smaller dialog surfaces.
// Headless clients have only one bank, shared by both drawing and reads.
static unsigned plane_capacity(unsigned owner) {
    return frames->plane_bytes >> !!frames->modal[owner];
}
static int surface_fits(unsigned owner, PopupBox box) {
    // A valid frame can occupy all the height. Validate its stride
    // but expose no client row until it grows beyond the caption.
    return owner < frames->owners && box.w && box.w <= (unsigned)SurfaceWidth &&
           3 * ((box.w + 31) & ~31u) <= plane_capacity(owner) / (box.h ? box.h : 1);
}
static u8 *plane_at(u8 *base, unsigned owner) {
    if (owner >= frames->owners || !frames->plane_bytes)
        fail("invalid plane owner", owner);
    if (frames->modal[owner] && !headless && base == frames->visible)
        return frames->painted + owner * frames->plane_bytes + plane_capacity(owner);
    return base + owner * frames->plane_bytes;
}
static u8 *surface_at(u8 *base, unsigned owner, unsigned x, unsigned y) {
    if (SeparatePlanes)
        return plane_at(base, owner) + surface_stride(owner) * y + 3 * x;
    if (owner >= Tiles)
        fail("invalid desktop tile", owner);
    return pixel_at(base, owner * Width + x, y);
}
static unsigned packed_stride(unsigned width) {
    return 3 * ((width + 31) & ~31u);
}
static void new_surface(unsigned owner, PopupBox box) {
    frames->stride[owner] = packed_stride(box.w);
    unsigned bytes = frames->stride[owner] * box.h;
    if (box.h && frames->stride[owner] > plane_capacity(owner) / box.h)
        fail("window exceeds reserved plane", owner);
    memset(plane_at(frames->painted, owner), 0, bytes);
    if (!headless)
        memset(plane_at(frames->visible, owner), 0, bytes);
    memset(frames->touched[owner], 0, ScreenHeight);
}
// Copy the overlap only. Expanding rows are visited bottom up, contracting
// rows top down. The caller clears every newly exposed pixel afterwards.
static void repack_surface(unsigned owner, PopupBox old, PopupBox next) {
    unsigned from = surface_stride(owner), to = packed_stride(next.w);
    if ((next.h && to > plane_capacity(owner) / next.h) ||
        (old.h && from > plane_capacity(owner) / old.h))
        fail("resize exceeds reserved plane", owner);
    if (from == to)
        return;
    unsigned rows = old.h < next.h ? old.h : next.h;
    unsigned bytes = 3 * (old.w < next.w ? old.w : next.w);
    u8 *drawn = plane_at(frames->painted, owner);
    u8 *shown = plane_at(frames->visible, owner);
    for (unsigned i = 0; i < rows; i++) {
        unsigned y = to > from ? rows - 1 - i : i;
        memmove(drawn + y * to, drawn + y * from, bytes);
        if (!headless)
            memmove(shown + y * to, shown + y * from, bytes);
    }
    frames->stride[owner] = to;
}
#include "transient.h"
static PaintArea *display_area(unsigned owner, unsigned view) {
    if (owner >= Clients || view > ChildLimit || (frames->saved_views[owner] & (1ul << view)))
        fail("invalid display view", view);
    return &frames->views[owner][view];
}
static int visible_pixel(unsigned owner, const PaintArea *p, unsigned x, unsigned y) {
    if (p->painting)
        return within_region(p->bounds, x, y) &&
               ((p->bounds >> 48) != 3 || in_region(&p->clip, x, y));
    return p == &frames->views[owner][0] && x < client_width(owner) && y < client_height(owner);
}
static u8 *area_pixel(unsigned owner, const PaintArea *p, unsigned x, unsigned y) {
    if (p->painting) {
        x += p->x;
        y += p->y;
    }
    if (x >= client_width(owner) || y >= client_height(owner))
        fail("display coordinate outside client", owner);
    if (p->transient)
        return transient_pixel(&transients[owner], x, y);
    // All client drawing passes through this validated, translated row.
    // A read can conservatively mark the row too. A later comparison
    // prevents it from being published as a change.
    frames->touched[owner][y] = 1;
    return surface_at(frames->painted, owner, x, y);
}
#include "bitmap.h"
#include "drawlist.h"
#include "screenblt.h"
#include "input.h"
typedef struct {
    u32 message, wp, position, time;
} InputEvent;
#pragma clang section bss = "ib_station"
static InputEvent inputs[Clients][QueueLength];
static u32 cursor_position, buttons, capture_owner;
#include "workspace.h"
#pragma clang section bss = ""
static unsigned key_head[Clients], key_count[Clients];
enum { StrokeEvent = 0x10001 };
static u8 stroke_phase[Clients];
// Events still resident in the broker must be observable by a wait
// without removing them, granting input credit or moving keyboard focus.
static u32 input_changes[Clients];
static u32 input_class(u32 message) {
    if (message == 0x200 || message == 0xa0)
        return QsMove;
    if ((message >= 0x201 && message <= 0x20e) || (message >= 0xa1 && message <= 0xa9))
        return QsButton;
    if (message == 0x1f || message == GainedForeground || message == ViewerCommand)
        return QsSend;
    return QsKey;
}
static void solid_rect(unsigned owner, PaintArea *area, int left, int top, int right, int bottom,
                       u32 rgb) {
    int masked = 0;
    if (area->painting) {
        u64 box = area->bounds;
        masked = (box >> 48) == 3;
        int x = box & 4095, y = box >> 12 & 4095;
        int r = box >> 24 & 4095, b = box >> 36 & 4095;
        if (left < x)
            left = x;
        if (right > r)
            right = r;
        if (top < y)
            top = y;
        if (bottom > b)
            bottom = b;
    } else {
        if (left < 0)
            left = 0;
        if (top < 0)
            top = 0;
        if (right > (int)client_width(owner))
            right = client_width(owner);
        if (bottom > (int)client_height(owner))
            bottom = client_height(owner);
    }
    if (left >= right || top >= bottom)
        return;
    u8 *first = area_pixel(owner, area, left, top);
    for (int y = top; y < bottom; y++) {
        u8 *p = area_pixel(owner, area, left, y);
        if (!masked && y != top) {
            memcpy(p, first, (right - left) * 3);
            continue;
        }
        for (int x = left; x < right; x++, p += 3)
            if (!masked || in_region(&area->clip, x, y))
                encode(p, 3, rgb);
    }
}
static void publish_client(unsigned owner) {
    if (desktop && !workspace && owner >= Tiles)
        fail("no display tile for window", owner);
    if (row_stream && !workspace) {
        unsigned size =
            pack_rows(row_packet, owner, ++frame_serial, frames->visible, frames->painted);
        if (!exact(Write, 1, row_packet, size))
            fail("display update", owner);
        return;
    }
    if (desktop) {
        // Do not publish a partially painted peer when this window
        // releases its DC. GetPixel still sees the caller's own writes.
        if (workspace) {
            output_workspace(publish_workspace(owner));
            return;
        }
        for (unsigned y = 0; y < Height; y++)
            memcpy(pixel_at(frames->visible, owner * Width, y),
                   pixel_at(frames->painted, owner * Width, y), 3 * Width);
        if (!exact(Write, 1, (void *)ppm_header(), PpmHeader) ||
            !exact(Write, 1, frames->visible, RgbLength))
            fail("display stream", owner);
    }
    return;
}
static void draw(unsigned owner, Message *msg) {
    PaintArea *area = display_area(owner, msg->view);
    if (msg->view && !area->painting && msg->op != AddUpdate && msg->op != SubtractUpdate &&
        msg->op != StartClip)
        fail("inactive display view", msg->view);
    if (msg->op >= BlitRead && msg->op <= BlitWithin) {
        if (!raster_packet(owner, msg))
            fail("invalid screen blit", owner);
        return;
    }
    if (msg->op == AddUpdate || msg->op == SubtractUpdate) {
        if (!adjust_region(owner, area, msg))
            fail("invalid update region", msg->view);
        return;
    }
    if (msg->op == StartClip) {
        int temporary = (msg->a & 3) == TransientDC;
        if (!(temporary ? start_transient(owner, area, msg) : clip_begin(owner, area, msg)))
            fail("invalid paint clip", msg->view);
        frames->open_views[owner] |= 1ul << msg->view;
        return;
    }
    if (msg->op == StopClip) {
        if (!area->painting)
            fail("inactive paint clip", owner);
        frames->open_views[owner] &= ~(1ul << msg->view);
        replace_region(&area->clip, 0);
        area->painting = 0;
        area->transient = 0;
        msg->value = 1;
        return;
    }
    if (msg->op == PaintText || msg->op == MeasureText || msg->op == BoundedText ||
        msg->op == EditText || msg->op == ScaledText) {
        draw_string(owner, area, msg);
        return;
    }
    if (msg->op == Present) {
        TransientSurface *layer = transients ? &transients[owner] : 0;
        if (layer && layer->view) {
            if (display_area(owner, layer->view)->painting ||
                (unsigned)layer->box.x + layer->box.w > client_width(owner) ||
                (unsigned)layer->box.y + layer->box.h > client_height(owner))
                fail("unfinished or displaced overlay", owner);
            swap_transient(owner, layer);
            publish_client(owner);
            swap_transient(owner, layer);
            layer->view = 0;
        } else
            publish_client(owner);
        return;
    }
    int left = (int)msg->a, top = (int)msg->b;
    if (msg->op == Pixel) {
        if (!visible_pixel(owner, area, left, top))
            msg->value = 0xffffffffu;
        else {
            const u8 *p = area_pixel(owner, area, left, top);
            msg->value = p[0] + 256u * p[1] + 65536u * p[2];
        }
        return;
    }
    if (msg->op != Rectangle)
        fail("unrecognized drawing request", msg->op);
    solid_rect(owner, area, left, top, (int)msg->c, (int)(msg->value >> 32), msg->value);
    msg->value = 1;
}
// draw_cost validated every boundary in this private request. Nested
// presentation, query, region and peer operations cannot reach this loop.
static void replay(unsigned owner, Message *list) {
    Message item;
    item.view = list->view;
    unsigned offset = 0;
    for (unsigned i = 0; i < list->a; i++) {
        offset += unpack_draw(&item, list->data + offset);
        draw(owner, &item);
        if (item.value != 1)
            fail("drawing failed", i);
    }
    list->value = list->a;
    list->n = 0;
}
static unsigned switch_workspace(unsigned action, u32 *hwnd);
static int tray_input(unsigned action, u32 time);
static int tray_navigation(const u8 *record, u32 time);
static void queue_input(const u8 *record, u32 time) {
    if (!valid_layout_record(record, workspace))
        fail("invalid or full key queue", record[0]);
    if (workspace && tray_navigation(record, time))
        return;
    unsigned slot = record[0] & 1;
    InputEvent e = {.wp = record[1], .time = time};
    if (record[0] == SwitchRecord && record[1] == CancelTracking) {
        // Menus and keyboard sizing can outlive the initiating click.
        // On detach, address only a currently captured window in this
        // workspace. With no capture, never synthesize an application key.
        if (!workspace || buttons || !capture_owner)
            return;
        slot = capture_owner - 1;
        e.message = 0x1f;
        e.wp = 0;
    } else if (record[0] == SwitchRecord) {
        slot = switch_workspace(record[1], &e.wp);
        if (slot == Clients)
            return;
        e.message = record[1] >= RequestMinimize ? ViewerCommand : GainedForeground;
    } else if ((record[0] & 0xfe) == StrokeRecord) {
        e.message = StrokeEvent;
        e.wp = record[2] | ((u32)record[1] << 8);
    } else if ((record[0] & 0xfe) == TextRecord) {
        // The client-side IME already committed this text. Pointer capture
        // cannot redirect it or change its selected keyboard target.
        e.message = 0x102;
        e.wp = little16(record + 2);
    } else if (record[0] & 128) {
        unsigned action = pointer_action(record);
        if (action != CancelPointer)
            cursor_position = slot * Width + pointer_x(record) + (pointer_y(record) << 16);
        if (workspace && tray_input(action, time))
            return;
        if (capture_owner && action != WheelUp && action != WheelDown)
            slot = capture_owner - 1;
        else if (workspace)
            slot = hit_popup(cursor_position & 65535, cursor_position >> 16);
        switch (action) {
        case MovePointer:
            e.message = 0x200;
            break;
        case LeftDown:
            buttons |= 1;
            e.message = 0x201;
            break;
        case LeftUp:
            buttons &= ~1u;
            e.message = 0x202;
            break;
        case RightDown:
            buttons |= 2;
            e.message = 0x204;
            break;
        case RightUp:
            buttons &= ~2u;
            e.message = 0x205;
            break;
        case WheelUp:
        case WheelDown:
            e.message = 0x20a;
            break;
        case CancelPointer:
            buttons = 0;
            e.message = 0x1f;
            break;
        }
        e.wp = buttons;
        if (action == WheelUp || action == WheelDown)
            e.wp |= (action == WheelUp ? 120u : 0u - 120u) << 16;
    }
    if (workspace && (!e.message || e.message == StrokeEvent || e.message == 0x102))
        slot = foreground();
    if (e.message != 0x200)
        child_foreground = 0;
    if (slot >= Clients || popup_disabled[slot])
        return;
    e.position = e.message == ViewerCommand ? record[1] : cursor_position;
    // Only adjacent unconsumed motion can be coalesced, never a click.
    input_changes[slot] |= input_class(e.message);
    if (e.message == 0x200 && key_count[slot]) {
        unsigned last = (key_head[slot] + key_count[slot] - 1) % QueueLength;
        if (inputs[slot][last].message == 0x200) {
            inputs[slot][last] = e;
            return;
        }
    }
    if (key_count[slot] >= QueueLength)
        fail("invalid or full key queue", slot);
    unsigned index = (key_head[slot] + key_count[slot]++) % QueueLength;
    inputs[slot][index] = e;
    if (workspace &&
        ((e.message >= 0x201 && e.message <= 0x205) || e.message == 0x1f ||
         e.message == StrokeEvent || e.message == GainedForeground || e.message == ViewerCommand)) {
        input_wait.owner = slot + 1;
        input_wait.index = key_head[slot] + key_count[slot] - 1;
        input_wait.delivered = 0;
        input_wait.press = e.message == 0x201 || e.message == 0x204;
        // A viewer action may first have to wait for WM_ACTIVATE in
        // the newly selected process. Cap the wait at two seconds to
        // keep an unresponsive app from blocking the desktop. No
        // click grant is involved. Presses retain the short deadline.
        int command = e.message == ViewerCommand || e.message == GainedForeground;
        input_wait.until = monotonic() + (command ? 2000000000ul : 100000000ul);
    }
}
// A complete shortcut takes one queue slot and earns one interactive
// credit. Expand one transition per GetMessage request, allowing posted
// WM_CHAR messages to precede the next release. No client must stay
// connected to finish an already accepted key sequence.
static InputEvent take_input(unsigned slot, int *fresh) {
    InputEvent e = inputs[slot][key_head[slot] % QueueLength];
    unsigned step = stroke_phase[slot];
    *fresh = !step;
    if (e.message == StrokeEvent) {
        unsigned mods = e.wp >> 8;
        u8 keys[3];
        unsigned count = 0;
        if (mods & WithControl)
            keys[count++] = 0x11;
        if (mods & WithShift)
            keys[count++] = 0x10;
        keys[count++] = e.wp;
        e.message = step < count ? 0x100 : 0x101;
        e.wp = keys[step < count ? step : 2 * count - 1 - step];
        if (++step < 2 * count) {
            stroke_phase[slot] = step;
            return e;
        }
        stroke_phase[slot] = 0;
    }
    if (input_wait.owner == slot + 1 && input_wait.index == key_head[slot])
        input_wait.delivered = 1;
    key_head[slot]++;
    key_count[slot]--;
    return e;
}
// The seat uses the existing ordered input pipe. At most one ordinary
// record can be read ahead; it waits for the normal input demand before
// it can change focus or give the guest any input credit.
static int seat_events, viewer_connected;
static u8 pending_key[4];
static unsigned key_bytes;
static int session_change(unsigned change, u32 time);
static int complete_key(void) {
    return key_bytes && key_bytes == input_size(pending_key[0]);
}
static int route_key(int consume) {
    u32 time = (monotonic() - session_start) / 1000000;
    if (seat_events && pending_key[0] == SeatRecord) {
        if (pending_key[2] || pending_key[3] ||
            pending_key[1] != (viewer_connected ? RemoteDisconnect : RemoteConnect))
            fail("invalid seat transition", pending_key[1]);
        if (!session_change(pending_key[1], time))
            return 0; // Keep this record until the posted queues have space.
        viewer_connected = !viewer_connected;
    } else if (consume)
        queue_input(pending_key, time);
    else
        return 0;
    key_bytes = 0;
    return 1;
}
static void read_key(int probe, int consume) {
    // Never block the peer on a fragmented header or coordinate pair.
    unsigned expected = key_bytes ? input_size(pending_key[0]) : 2;
    long n = transfer(Read, 0, pending_key + key_bytes, expected - key_bytes);
    // Nonblocking message retrieval may have a pending WM_PAINT even
    // when there is no keyboard stream. A partial record remains an error.
    if (!n && !key_bytes && probe)
        return;
    if (n <= 0)
        fail("desktop input closed", key_bytes);
    key_bytes += n;
    if (complete_key())
        route_key(consume);
}
static void pointer_request(unsigned owner, Message *m) {
    m->value = 0;
    if (m->n || m->a > 3 || !desktop) {
        m->n = 0;
        m->error = 50;
        return;
    }
    if (!m->a) {
        m->b = cursor_position;
        m->value = 1;
    } else if (m->a == 1) {
        if (capture_owner && capture_owner != owner + 1) {
            m->error = 5;
            return;
        }
        m->value = capture_owner == owner + 1;
        capture_owner = owner + 1;
    } else if (m->a == 2) {
        m->value = capture_owner == owner + 1;
        if (m->value)
            capture_owner = 0;
    } else
        m->value = capture_owner == owner + 1;
}
