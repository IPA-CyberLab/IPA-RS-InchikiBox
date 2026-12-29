// Differential check for the desktop broker. Build the reference surface
// from each owner's last publication, even when a peer is mid-paint.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
#include "clearframes.h"
static _Noreturn void fail(const char *reason, u64 detail) {
    say(reason);
    hex(detail);
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static Framebuffer desktop_frames;
static u8 reference[TallFrame], replayed[TallFrame], full[TallFrame];
static u8 packet_bytes[TallLimit];
static unsigned sequence, received, calls, fail_call;
static int collect_rows(u8 *data, unsigned count) {
    CHECK(count && count <= WorkspaceChunk && count <= ActiveScreenLimit - received);
    if (++calls == fail_call)
        return 0;
    memcpy(packet_bytes + received, data, count);
    received += count;
    return 1;
}
static void chunks(void) {
    // A full-screen change must cross several chunk boundaries. Validate
    // byte-for-byte identity with the original contiguous wire format.
    unsigned n = RowHeader;
    changed_count = Height;
    for (unsigned y = 0; y < Height; y++) {
        changed_rows[y] = (RowSpan){y, 0, 2 * RowBlocks};
        u8 *line = pixel_at(workspace_pixels, 0, y);
        for (unsigned i = 0; i < RowWidth * 2; i++)
            line[i] = (u8)(y + i * 17);
        n += 4 + RowWidth * 2;
    }
    CHECK(n == ActiveScreenLimit);
    fail_call = 3;
    CHECK(!stream_workspace(n, 15, collect_rows) && calls == 3);
    received = calls = fail_call = 0;
    CHECK(stream_workspace(n, 15, collect_rows) && calls > 3 && received == n);
    CHECK(row_length(packet_bytes, 15, 1) == n);
    for (unsigned y = 0; y < Height; y++) {
        const u8 *entry = packet_bytes + RowHeader + y * (4 + RowWidth * 2);
        CHECK(decode(entry, 2) == y && entry[2] == 0 && entry[3] == 2 * RowBlocks);
        for (unsigned i = 0; i < RowWidth * 2; i++)
            CHECK(entry[4 + i] == (u8)(y + i * 17));
    }
    CHECK(apply_rows(replayed, packet_bytes, n, 15, 1));
    for (unsigned i = 0; i < RgbLength; i++)
        CHECK(replayed[i] == workspace_pixels[i]);
    received = calls = changed_count = 0;
    CHECK(stream_workspace(RowHeader, 16, collect_rows) && calls == 1 && received == RowHeader);
    CHECK(apply_rows(replayed, packet_bytes, received, 16, 1));
    memset(replayed, 0, sizeof replayed);
    memset(workspace_pixels, 0, RgbLength);
}
static int same_rgb(const u8 *a, const u8 *b) {
    for (unsigned i = 0; i < RgbLength; i += 16)
        if (!same_block(a + i, b + i))
            return 0;
    return 1;
}
static unsigned compare(unsigned owner) {
    if (owner < Clients) {
        for (unsigned y = 0; y < Height; y++)
            memcpy(pixel_at(reference, owner * Width, y), surface_at(frames->painted, owner, 0, y),
                   RowWidth);
    }
    unsigned n = owner < Clients ? publish_workspace(owner) : compose();
    CHECK(n <= ActiveScreenLimit);
    for (unsigned i = 0; i < Tiles; i++)
        for (unsigned y = 0; y < Height; y++)
            for (unsigned byte = 0; byte < RowWidth; byte += 16)
                CHECK(same_block(surface_at(frames->visible, i, 0, y) + byte,
                                 pixel_at(reference, i * Width, y) + byte));
    if (row_stream) {
        received = calls = 0;
        CHECK(stream_workspace(n, ++sequence, collect_rows) && received == n);
        CHECK(apply_rows(replayed, row_packet, n, sequence, 1));
        CHECK(same_rgb(replayed, workspace_pixels));
    }
    // Use the same overlay rules but force all rows through the original
    // composition, including both shadows and the entire wallpaper.
    int old = row_stream;
    u8 *saved = workspace_pixels;
    row_stream = 0;
    workspace_pixels = full;
    compose();
    CHECK(same_rgb(saved, full));
    workspace_pixels = saved;
    row_stream = old;
    return n;
}
static void layout(void) {
    popup_boxes[0] = (PopupBox){-12, 20, 512, 360};
    popup_boxes[1] = (PopupBox){316, -25, 452, 384};
    popup_shown[0] = popup_shown[1] = 1;
    order_popup(1, 1);
    for (unsigned i = 0; i < Tiles; i++)
        solid_rect(i, &frames->views[i][0], 0, 0, Width, Height, (i + 1) * 0x204080u);
}
static void exercise(void) {
    clear_frames();
    memset(reference, 0, sizeof reference);
    memset(replayed, 0, sizeof replayed);
    memset(workspace_pixels, 0, RgbLength);
    presented[0] = presented[1] = 0;
    layout();
    compare(1);
    compare(0);
    CHECK(compare(0) == RowHeader);
    CHECK(compare(1) == RowHeader);
    // A read and an identical write do not count as a changed row.
    u8 *p = area_pixel(0, &frames->views[0][0], 50, 25);
    CHECK(decode(p, 3) == 0x204080);
    encode(p, 3, 0x204080);
    CHECK(compare(0) == RowHeader);
    // One covered pixel may become visible later without further drawing.
    encode(area_pixel(0, &frames->views[0][0], 450, 45), 3, 0xffffff);
    CHECK(compare(0) == RowHeader);
    order_popup(0, 1);
    compare(Clients);
    CHECK(decode(pixel_at(workspace_pixels, 438, 65), 3) == 0xffffff);
    // An offset child touches source row 29, translated to screen row 49.
    PaintArea *sub = &frames->views[0][1];
    sub->painting = 1;
    sub->x = 41;
    sub->y = 22;
    sub->bounds = pack_region(1, 0, 65, 20) | (2ul << 48);
    solid_rect(0, sub, 0, 7, 70, 8, 0xffa500);
    unsigned n = compare(0);
    if (row_stream) {
        CHECK(n > RowHeader && decode(row_packet + RowHeader, 2) == 49);
        CHECK(n == RowHeader + 4 + 16u * (row_packet[RowHeader + 3] - row_packet[RowHeader + 2]));
    }
    for (unsigned i = 0; i < 96; i++) {
        unsigned a = i & 1;
        if (!(i % 7)) {
            popup_boxes[a].x = (int)(i * 107 % 1700) - 500;
            popup_boxes[a].y = (int)(i * 43 % 970) - 370;
            order_popup(i >> 1 & 1, 1);
            popup_shown[a] = !!(i % 3);
            compare(Clients);
        }
        // The other half already contains uncommitted client writes.
        for (unsigned g = 0; g < Tiles; g++) {
            unsigned w = client_width(g), h = client_height(g);
            int y = (i * 153 + g * 17) % h;
            solid_rect(g, &frames->views[g][0], (i * 33 + g) % w, y, w, y + 1 + i % 23,
                       i * 1037 + g);
        }
        compare(a);
    }
    popup_boxes[0] = (PopupBox){0, 0, MaxWidth, Height};
    popup_boxes[1] = (PopupBox){MaxWidth, 0, MaxWidth, Height};
    popup_shown[0] = popup_shown[1] = 1;
    compare(Clients);
    for (unsigned i = 0; i < Tiles; i++) {
        encode(area_pixel(i, &frames->views[i][0], 0, 0), 3, 0x083221);
        encode(area_pixel(i, &frames->views[i][0], MaxWidth - 1, Height - 1), 3, 0x533fff);
        compare(i);
    }
}
// A separate process per mode makes the CPU and peak RSS comparable.
// Use the same drawing and wire encoder, including serialization to fd 1.
static void benchmark(int rows) {
    row_stream = 1;
    layout();
    for (unsigned i = 0; i < 512; i++) {
        unsigned owner = i & 1;
        PaintArea *view = &frames->views[owner][0];
        unsigned y = (i / 2 % 10) * 28 + 32;
        if (i >= 2) {
            unsigned previous = ((i / 2 - 1) % 10) * 28 + 32;
            solid_rect(owner, view, 28, previous, 244, previous + 28, (owner + 1) * 0x204080u);
        }
        solid_rect(owner, view, 28, y, 244, y + 28, 0x8f7844u + i * 43);
        unsigned n;
        if (rows)
            n = publish_workspace(owner);
        else {
            for (unsigned j = 0; j < Height; j++)
                memcpy(surface_at(frames->visible, owner, 0, j),
                       surface_at(frames->painted, owner, 0, j), RowWidth);
            presented[owner] = 1;
            n = compose();
        }
        CHECK(n <= ActiveScreenLimit);
        CHECK(stream_workspace(n, ++sequence, write_screen_rows));
    }
}
// Cover both partial writes and every overlapping eight-pixel tail.
// Model a neighboring color on both sides of each unaligned span.
static void span_edges(void) {
    const SkyRun span = {0, 0x12, 0xc7, 0x34};
    const u8 rgb[] = {span.r, span.g, span.b};
    u8 line[3 * MaxSurfaceWidth + 8];
    for (unsigned count = 1; count <= MaxSurfaceWidth; count++) {
        unsigned left = 1 + count % 7;
        memset(line, 0x7a, sizeof line);
        sky_span(line + left, count, &span);
        for (unsigned i = 0; i < sizeof line; i++)
            CHECK(line[i] == (i >= left && i < left + 3 * count ? rgb[(i - left) % 3] : 0x7a));
    }
}
// Check every reconstructed byte against the fingerprints recorded
// from the two original backgrounds. No desktop or client input here.
static void check_background(void) {
    u8 row[MaxSurfaceWidth * 3];
    CHECK(Height * sizeof *sky < RgbLength / 6);
    u64 hash = 14695981039346656037ull;
    for (unsigned y = 0; y < Height; y++) {
        unsigned end = 0;
        for (unsigned i = 0; end < MaxSurfaceWidth; i++) {
            CHECK(i < SkyLimit && sky[y][i].end > end && sky[y][i].end <= MaxSurfaceWidth);
            end = sky[y][i].end;
        }
        background_row(row, y);
        for (unsigned i = 0; i < sizeof row; i++)
            hash = (hash ^ row[i]) * 1099511628211ull;
    }
    CHECK(hash == (tall_screen ? 0x8ef1acd2ddec414bull : 0x0cae98da304377e7ull));
}
void boot(long *args) {
    desktop = wide_screen = workspace = 1;
    frames = &desktop_frames;
    setup_planes(ClientLimit);
    CHECK(frames->pixel_bytes == 2 * ClientLimit * MaxWidth * Tiles * MaxHeight * 3);
    workspace_setup();
    row_packet = packet_bytes;
    if (args[0] == 2) {
        const char *opt = (char *)args[2];
        if (!opt[0] || opt[1] || (opt[0] != 'f' && opt[0] != 'r'))
            quit(2);
        benchmark(opt[0] == 'r');
        quit(0);
    }
    if (args[0] != 1)
        quit(2);
    span_edges();
    check_background();
    chunks();
    exercise();
    row_stream = 1;
    exercise();
    tall_screen = 1;
    clients = ClientLimit;
    setup_planes(clients);
    CHECK(frames->pixel_bytes == 2 * ClientLimit * MaxWidth * Tiles * TallHeight * 3);
    workspace_setup();
    check_background();
    chunks();
    exercise();
    // Keep the lower-right pixel of each maximized client private.
    for (unsigned i = 0; i < ClientLimit; i++) {
        popup_boxes[i] = (PopupBox){0, 0, ScreenWidth, ScreenHeight};
        new_surface(i, popup_boxes[i]);
        encode(area_pixel(i, &frames->views[i][0], 1023, 719), 3, 0x123400 + i);
    }
    for (unsigned i = 0; i < ClientLimit; i++) {
        CHECK(decode(surface_at(frames->painted, i, 1023, 719), 3) == 0x123400 + i);
        CHECK(!decode(surface_at(frames->visible, i, 1023, 719), 3));
        popup_shown[i] = 1;
        order_popup(i, 1);
        publish_workspace(i);
        CHECK(decode(pixel_at(workspace_pixels, 1023, 719), 3) == 0x123400 + i);
    }
    // Headless mode reserves just one aligned surface per process.
    // The last pixel including row padding must not cross into its peer.
    headless = 1;
    workspace = tall_screen = wide_screen = 0;
    virtual_width = 321;
    virtual_height = 97;
    setup_planes(ClientLimit);
    CHECK(frames->painted == frames->visible && frames->plane_bytes == 352u * 97 * 3);
    CHECK(frames->pixel_bytes == ClientLimit * frames->plane_bytes);
    for (unsigned i = 0; i < ClientLimit; i++) {
        new_surface(i, (PopupBox){0, 0, 321, 97});
        encode(surface_at(frames->painted, i, 320, 96), 3, 0x246800 + i);
    }
    for (unsigned i = 0; i < ClientLimit; i++) {
        CHECK(!decode(surface_at(frames->painted, i, 0, 0), 3));
        CHECK(decode(surface_at(frames->painted, i, 320, 96), 3) == 0x246800 + i);
    }
    quit(0);
}
