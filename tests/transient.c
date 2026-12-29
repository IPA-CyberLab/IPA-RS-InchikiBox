// Exercise the actual broker painting and presentation path. The unit runner
// discards the wire image after checking the broker's published pixels.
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
static Framebuffer frame;
static u8 transient_bytes[ScreenLimit];
static Message begin(int x, int y, unsigned width, unsigned height) {
    return (Message){.op = StartClip,
                     .view = 1,
                     .a = TransientDC | (width << 4) | (height << 16),
                     .b = x,
                     .c = y,
                     .value = pack_region(0, 0, width, height)};
}
static void denied(Message m) {
    CHECK(!start_transient(0, &frames->views[0][m.view], &m));
    CHECK(!transients[0].view && !frames->views[0][m.view].painting);
}
static unsigned pixel(u8 *base, unsigned owner, unsigned x, unsigned y) {
    return decode(surface_at(base, owner, x, y), 3);
}
static void display(unsigned owner) {
    Message m = {.op = Present};
    draw(owner, &m);
}
static void popup(unsigned owner, unsigned color) {
    Message m = begin(10, 6, 48, 32);
    draw(owner, &m);
    CHECK((m.value >> 48) == 2);
    // Reject another pending layer even on a distinct child.
    Message another = begin(42, 12, 14, 11);
    another.view = 2;
    CHECK(!start_transient(owner, &frames->views[owner][2], &another));
    PaintArea *p = &frames->views[owner][1];
    CHECK(p->transient == transients[owner].pixels);
    solid_rect(owner, p, -7, -5, 64, 63, color);
    m = (Message){.op = StopClip, .view = 1};
    draw(owner, &m);
    CHECK(!p->transient && !p->painting && !frames->open_views[owner]);
}
static void four_layers(void) {
    clear_frames();
    for (unsigned i = 0; i < ClientLimit; i++) {
        presented[i] = 0;
        popup_boxes[i] = (PopupBox){16 + 252 * i, 20, 236, 344};
        popup_shown[i] = 1;
        solid_rect(i, &frames->views[i][0], 0, 0, 236, 344, 0x123400 + i);
        popup(i, 0x757800 + i);
    }
    // A late worker must not swap pixels into the other backing plane.
    for (unsigned k = 0; k < ClientLimit; k++) {
        unsigned i = (k + 2) % ClientLimit;
        display(i);
        CHECK(!transients[i].view);
        CHECK(decode(surface_at(frames->visible, i, 10, 6), 3) == 0x757800 + i);
        CHECK(decode(surface_at(frames->painted, i, 10, 6), 3) == 0x123400 + i);
        CHECK(decode(pixel_at(workspace_pixels, 26 + 252 * i, 26), 3) == 0x757800 + i);
    }
    for (unsigned i = 0; i < ClientLimit; i++) {
        display(i);
        CHECK(decode(pixel_at(workspace_pixels, 26 + 252 * i, 26), 3) == 0x123400 + i);
    }
}
static void exercise(void) {
    const unsigned bg = 0x252f65, one = 0x00c4e2, two = 0xbe8292;
    clear_frames();
    presented[0] = presented[1] = 0;
    order_popup(1, 1);
    for (unsigned id = 0; id < Tiles; id++) {
        popup_boxes[id] = (PopupBox){id * Width, 0, Width, Height};
        popup_shown[id] = 1;
        solid_rect(id, &frames->views[id][0], 0, 0, Width, Height, bg);
        display(id);
    }
    popup(0, one);
    popup(1, two);
    // The peer publishes first. A new base-layer write under the other
    // popup must survive even if the covering rectangle was drawn earlier.
    solid_rect(0, &frames->views[0][0], 10, 6, 11, 7, 0x505a64);
    display(1);
    CHECK(pixel(frames->visible, 0, 10, 6) == bg && pixel(frames->visible, 1, 10, 6) == two);
    CHECK(pixel(frames->painted, 1, 10, 6) == bg && transients[0].view == 1 && !transients[1].view);
    display(0);
    CHECK(pixel(frames->visible, 0, 10, 6) == one && pixel(frames->visible, 0, 57, 37) == one);
    CHECK(pixel(frames->visible, 0, 58, 37) == bg && pixel(frames->visible, 0, 57, 38) == bg);
    CHECK(pixel(frames->visible, 1, 57, 37) == two);
    CHECK(pixel(frames->painted, 0, 10, 6) == 0x505a64);
    if (workspace)
        CHECK(decode(pixel_at(workspace_pixels, 10, 6), 3) == one);
    display(0);
    CHECK(pixel(frames->visible, 0, 10, 6) == 0x505a64 && pixel(frames->visible, 0, 57, 37) == bg);
    if (workspace)
        CHECK(decode(pixel_at(workspace_pixels, 10, 6), 3) == 0x505a64);
    CHECK(pixel(frames->visible, 1, 10, 6) == two);
    display(1);
    CHECK(pixel(frames->visible, 1, 10, 6) == bg);
    // An unpainted second surface cannot read back old content.
    CHECK(decode(transients[0].pixels, 3) == one);
    Message m = begin(-1, 0, 12, 7);
    m.value = pack_region(1, 0, 12, 7);
    draw(0, &m);
    CHECK(!decode(area_pixel(0, &frames->views[0][1], 11, 6), 3));
    m = (Message){.op = StopClip, .view = 1};
    draw(0, &m);
    display(0);
    CHECK(!pixel(frames->visible, 0, 0, 0) && pixel(frames->visible, 1, 0, 0) == bg);
    display(0);
    CHECK(pixel(frames->visible, 0, 0, 0) == bg && pixel(frames->visible, 0, 10, 6) == 0x505a64);
}
void boot(void) {
    frames = &frame;
    setup_transients(ClientLimit);
    row_packet = transient_bytes;
    wide_screen = 1;
    setup_planes(Tiles);
    denied(begin(10, 5, 10, 10));
    desktop = 1;
    Message m = begin(10, 5, 10, 10);
    m.view = 0;
    denied(m);
    m = begin(1, 1, 8, 8);
    m.value = 0;
    denied(m);
    m = begin(1, 1, 8, 8);
    m.n = 1;
    denied(m);
    denied(begin(-1, 0, 1, 1));
    denied(begin(Width - 1, Height - 1, 2, 1));
    denied(begin(0, 0, Width + 1, 10));
    for (row_stream = 0; row_stream <= 1; row_stream++)
        exercise();
    workspace = 1;
    setup_planes(ClientLimit);
    workspace_setup();
    for (row_stream = 0; row_stream <= 1; row_stream++)
        exercise();
    for (row_stream = 0; row_stream <= 1; row_stream++)
        four_layers();
    tall_screen = 1;
    clients = ClientLimit;
    setup_planes(clients);
    setup_transients(clients);
    workspace_setup();
    row_stream = 1;
    popup_boxes[0] = (PopupBox){0, 0, ScreenWidth, ScreenHeight};
    new_surface(0, popup_boxes[0]);
    denied(begin(0, 0, 1024, 193));
    m = begin(0, 528, 1024, 192);
    draw(0, &m);
    encode(area_pixel(0, &frames->views[0][1], 1023, 191), 3, 0x1199ee);
    m = (Message){.op = StopClip, .view = 1};
    draw(0, &m);
    display(0);
    CHECK(pixel(frames->visible, 0, 1023, 719) == 0x1199ee);
    CHECK(!pixel(frames->painted, 0, 1023, 719));
    display(0);
    CHECK(!pixel(frames->visible, 0, 1023, 719));
    quit(0);
}
