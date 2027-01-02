#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 value) {
    say(s);
    hex(value);
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
// Exercise the broker directly including requests the worker rejects.
static int delivery_deferred;
static u32 deliver(unsigned caller, Message *m) {
    return desk_request(caller, m, 123000000, &delivery_deferred);
}
static u64 announce(unsigned i) {
    Message m = {.op = PublishWindow,
                 .value = i == 1 ? 2 : 0,
                 .a = 2,
                 .b = 1,
                 .n = 16,
                 .data = {'A', 0, 0xe5, 0x65, 1, 0xc0, 0, 5, 0, 0, 0, 0x84}};
    CHECK(!deliver(i, &m) && !delivery_deferred && m.value);
    return m.value;
}
static Framebuffer buffers;
static void saved_positions(u64 target) {
    Message read = {.op = InspectPopup, .value = target, .a = 1};
    Message m = read;
    CHECK(!deliver(1, &m) && m.n == PopupInfoBytes && decode(m.data + SavedBytes, 4) == 0x0500c001);
    SavedPlacement p;
    CHECK(unpack_placement(m.data, &p));
    CHECK(p.normal_box.w == Width && p.min_x == ~0u && !p.restore_maximized);
    Message change = {.op = SavePlacement, .value = target, .n = SavedBytes};
    p.max_x = 9;
    p.max_y = 14;
    pack_placement(change.data, p);
    m = change;
    CHECK(deliver(1, &m) == 5);
    m = change;
    m.n--;
    CHECK(deliver(0, &m) == 87);
    m = change;
    m.data[24] |= 4;
    CHECK(deliver(0, &m) == 87);
    m = change;
    encode(m.data + 4, 4, pair16(65535, 44));
    CHECK(deliver(0, &m) == 87);
    m = change;
    m.op = MovePopup;
    m.b = pair16(Width, Height);
    encode(m.data, 4, pair16(Parked, 0));
    CHECK(deliver(0, &m) == 87);
    m = read;
    CHECK(!deliver(1, &m) && unpack_placement(m.data, &p) && p.max_x == ~0u);
    m = change;
    CHECK(!deliver(0, &m));
    m = read;
    CHECK(!deliver(1, &m) && unpack_placement(m.data, &p) && p.max_x == 9 && p.max_y == 14);
    m = read;
    m.a = 3;
    CHECK(deliver(1, &m) == 87);
}
static void test_geometry(u64 sender, u64 receiver) {
    frames = &buffers;
    setup_planes(Tiles);
    Message query = {.op = InspectPopup, .value = sender};
    CHECK(!deliver(1, &query) && query.value && !query.c && query.b == pair16(Width, Height));
    Message move = {
        .op = MovePopup, .value = sender, .a = pair16(-12, 6), .b = pair16(100, 42), .c = 1};
    Message m = move;
    CHECK(deliver(1, &m) == 5 && !popup_shown[0]);
    m = move;
    m.value = receiver;
    CHECK(deliver(0, &m) == 5);
    m = move;
    m.n = 5;
    CHECK(deliver(0, &m) == 87);
    m = move;
    m.b = pair16(Width + 1, 12);
    CHECK(deliver(0, &m) == 87);
    m = move;
    m.a = pair16(0, 16384);
    CHECK(deliver(0, &m) == 87);
    m = move;
    m.b = pair16(100, 0);
    CHECK(deliver(0, &m) == 87);
    m = move;
    frames->views[0][0].painting = 1;
    CHECK(deliver(0, &m) == 170);
    frames->views[0][0].painting = 0;
    m = move;
    CHECK(!deliver(0, &m) && m.value);
    query = (Message){.op = InspectPopup, .value = sender};
    CHECK(!deliver(1, &query) && query.value && query.a == move.a && query.b == move.b && query.c);
    solid_rect(0, &frames->views[0][0], -999, -999, 999, 999, 0x332211);
    CHECK(visible_pixel(0, &frames->views[0][0], 99, 41) &&
          !visible_pixel(0, &frames->views[0][0], 100, 41) &&
          !visible_pixel(0, &frames->views[0][0], 99, 42));
    CHECK(decode(pixel_at(frames->painted, 99, 41), 3) == 0x332211);
    CHECK(!decode(pixel_at(frames->painted, 100, 41), 3));
    CHECK(!decode(pixel_at(frames->painted, 0, 42), 3));
    Message clip = {.op = AddUpdate, .c = 500, .value = 500};
    draw(0, &clip);
    CHECK(clip.value == ((2ul << 48) | (100ul << 24) | (42ul << 36)));
    m = move;
    m.b = pair16(10, 12);
    m.c = 0;
    CHECK(!deliver(0, &m));
    CHECK(!deliver(0, &move));
    CHECK(!decode(pixel_at(frames->painted, 99, 41), 3) &&
          decode(pixel_at(frames->painted, 9, 11), 3) == 0x332211);
    CHECK(describe_region(&frames->views[0][0].update) == (1ul << 48));
}
static void test_order(u64 first, u64 second) {
    Message m = {.op = RelatedPopup, .value = DesktopHandle, .a = 5};
    CHECK(!deliver(0, &m) && m.value == second);
    m = (Message){.op = RelatedPopup, .value = second, .a = 2};
    CHECK(!deliver(1, &m) && m.value == first);
    m = (Message){.op = RelatedPopup, .value = first, .a = 3};
    CHECK(!deliver(0, &m) && m.value == second);
    m = (Message){
        .op = MovePopup, .value = second, .a = pair16(40, 25), .b = pair16(100, 42), .c = 1};
    CHECK(!deliver(1, &m));
    m = (Message){.op = HitPopup, .a = 41, .b = 32};
    CHECK(!deliver(0, &m) && m.value == second);
    m = (Message){
        .op = MovePopup, .value = second, .a = pair16(40, 25), .b = pair16(100, 42), .c = 3};
    CHECK(!deliver(1, &m));
    m = (Message){.op = HitPopup, .a = 41, .b = 32};
    CHECK(!deliver(0, &m) && m.value == first);
    m = (Message){.op = HitPopup, .a = 88, .b = 32};
    CHECK(!deliver(0, &m) && m.value == DesktopHandle);
    m = (Message){.op = HitPopup, .a = 4, .b = ~0u};
    CHECK(!deliver(0, &m) && !m.value);
    queue_input((u8[]){1, 'A'}, 12);
    CHECK(!key_count[1]);
}
static void test_focus_state(u64 first, u64 second) {
    Message m = {.op = PublishFocus, .a = 3, .value = first};
    CHECK(deliver(1, &m) == 5 && !desk[0].focus);
    m = (Message){.op = PublishFocus, .a = 4, .value = first};
    CHECK(deliver(0, &m) == 87 && !desk[0].focus);
    m = (Message){.op = PublishFocus, .a = 3, .value = first};
    CHECK(!deliver(0, &m) && m.value && m.b == 1);
    m = (Message){.op = ReadGuiThread};
    CHECK(!deliver(1, &m) && m.value == first && m.b == 3);
    m = (Message){.op = ReadGuiThread, .a = desk[1].thread};
    CHECK(!deliver(0, &m) && m.value == second && !m.b);
    m = (Message){.op = ReadGuiThread, .a = 0xfffffff0};
    CHECK(deliver(1, &m) == 1444 && !m.value);
    m = (Message){.op = PromotePopup, .value = second};
    CHECK(deliver(0, &m) == 5);
    popup_disabled[1] = 0;
    m = (Message){.op = PromotePopup, .value = second};
    CHECK(deliver(1, &m) == 5 && keyboard_owner == 1);
    workspace = 1;
    setup_planes(Tiles);
    m = (Message){.op = PromotePopup, .value = second, .a = 1};
    CHECK(deliver(1, &m) == 5 && keyboard_owner == 1);
    m = (Message){.op = MovePopup,
                  .value = second,
                  .a = pair16(40, 25),
                  .b = pair16(100, 42),
                  .c = PopupVisible | RaisePopup | ActivatePopup};
    CHECK(!deliver(1, &m) && keyboard_owner == 1);
    // A simultaneous independent show cannot cover the dialog that
    // still receives Enter. A later trusted activation can reorder it.
    CHECK(popup_order[0] == 0 && foreground() == 0);
    child_mode = launched[1].started = child_foreground = 1;
    CHECK(can_activate(1));
    // Trusted keyboard input invalidates an unused child activation.
    queue_input((u8[]){0, 'A'}, 12);
    CHECK(!child_foreground && !can_activate(1));
    key_count[0] = 0;
    m = (Message){.op = PromotePopup, .value = second};
    CHECK(deliver(1, &m) == 5 && keyboard_owner == 1);
    capture_owner = 1;
    m = (Message){.op = PromotePopup, .value = second};
    CHECK(deliver(0, &m) == 5 && keyboard_owner == 1);
    capture_owner = 0;
    m = (Message){.op = PromotePopup, .value = second, .a = 1};
    CHECK(deliver(0, &m) == 5 && keyboard_owner == 1);
    m = (Message){.op = PromotePopup, .value = second};
    CHECK(!deliver(0, &m) && keyboard_owner == 2 && desk[1].activate && desk[0].deactivate);
    m = (Message){.op = PromotePopup, .value = first};
    CHECK(deliver(1, &m) == 5 && keyboard_owner == 2);
    select_foreground(0);
    child_mode = launched[1].started = 0;
    desk[1].deactivate = 0;
    input_wait.owner = 2;
    input_wait.delivered = input_wait.press = 1;
    input_wait.until = 122999999;
    m = (Message){.op = PromotePopup, .value = second, .a = 1};
    CHECK(deliver(1, &m) == 5 && keyboard_owner == 1);
    input_wait.until = 123000001;
    m = (Message){.op = PromotePopup, .value = second, .a = 1};
    CHECK(!deliver(1, &m) && keyboard_owner == 2 && desk[0].deactivate && !input_wait.press);
    m = (Message){.op = PromotePopup, .value = second, .a = 1};
    CHECK(deliver(1, &m) == 5);
    input_done(1);
    workspace = keyboard_owner = desk[0].deactivate = 0;
    m = (Message){.op = PublishFocus, .a = 0, .value = first};
    CHECK(!deliver(0, &m) && m.value && !m.b);
}
static void test_panels(void) {
    desktop = workspace = wide_screen = 1;
    setup_planes(Tiles);
    workspace_setup();
    popup_boxes[0] = (PopupBox){-10, -2, 500, 302};
    popup_boxes[1] = (PopupBox){320, 200, 460, 240};
    popup_shown[0] = popup_shown[1] = presented[0] = presented[1] = 1;
    popup_disabled[0] = popup_disabled[1] = 0;
    order_popup(0, 1);
    encode(surface_at(frames->visible, 0, 10, 2), 3, 0x102030);
    encode(surface_at(frames->visible, 0, 330, 202), 3, 0x123456);
    encode(surface_at(frames->painted, 0, 330, 202), 3, 0xff0000);
    encode(surface_at(frames->visible, 1, 0, 0), 3, 0x8090ab);
    compose();
    CHECK(decode(workspace_pixels, 3) == 0x102030);
    CHECK(decode(pixel_at(workspace_pixels, 320, 200), 3) == 0x123456);
    order_popup(1, 1);
    compose();
    CHECK(decode(pixel_at(workspace_pixels, 320, 200), 3) == 0x8090ab);
    CHECK(foreground() == 1 && hit_popup(320, 200) == 1);
    // A click on the other window may already be waiting in the input
    // pipe. It must not break Ctrl+C between key down and key up.
    u64 limit = ~0ul;
    int fresh;
    queue_input((u8[]){StrokeRecord, WithControl, 'C', 0}, 122);
    CHECK(defer_input(&limit) && !input_wait.press && input_wait.owner == 2);
    for (unsigned i = 0; i < 4; i++) {
        InputEvent key = take_input(1, &fresh);
        CHECK(fresh == !i && key.wp == (i == 1 || i == 2 ? 'C' : 0x11));
        CHECK(key.message == (i < 2 ? 0x100 : 0x101));
        CHECK(input_wait.delivered == (i == 3) && !input_wait.press);
        input_done(0);
        CHECK(defer_input(&limit));
        input_done(1);
        CHECK(!!input_wait.owner == (i != 3));
    }
    CHECK(!defer_input(&limit) && !stroke_phase[1] && !key_count[1]);
    limit = ~0ul;
    queue_input((u8[]){0, 'B'}, 123);
    queue_input((u8[]){128, 2 | 16, 64, 200}, 124);
    CHECK(defer_input(&limit) && limit == input_wait.until);
    CHECK(take_input(1, &fresh).wp == 'B' && fresh);
    input_done(1);
    CHECK(input_wait.owner == 2 && !input_wait.delivered);
    CHECK(take_input(1, &fresh).message == 0x201 && input_wait.delivered);
    input_done(0);
    CHECK(input_wait.owner == 2);
    Message capture = {.op = PointerState, .a = 1};
    pointer_request(1, &capture);
    input_done(1);
    CHECK(!defer_input(&limit) && capture_owner == 2);
    queue_input((u8[]){128, 1, 20, 10}, 125);
    CHECK(!key_count[0] && take_input(1, &fresh).position == pair16(20, 10));
    queue_input((u8[]){128, 3, 20, 10}, 126);
    input_wait.until = 1;
    CHECK(!defer_input(&limit) && !input_wait.owner);
    popup_shown[1] = 0;
    popup_boxes[0] = (PopupBox){16383, -16384, 1, 1};
    compose();
    CHECK(foreground() == 0);
    u8 row[MaxSurfaceWidth * 3];
    for (unsigned y = 0; y < Height; y++) {
        background_row(row, y);
        for (unsigned i = 0; i < sizeof row; i++)
            CHECK(workspace_pixels[y * sizeof row + i] == row[i]);
    }
}
// Drive the actual batched waits without a display or a wall-clock race.
static Message poll_queue(u32 mask, u32 flags) {
    Channel *ch = channels;
    ch->pending = (Message){.op = WaitBatch, .n = 16, .a = 1};
    encode(ch->pending.data, 8, MSG_WAIT_BASE | ((u64)mask << MsgShift) | flags | 7);
    encode(ch->pending.data + 8, 8, ~0ul);
    u64 limit = ~0ul;
    int input = -1;
    service_waiters(0, &limit, &input);
    Message m;
    CHECK(packet(Read, ch->reply[0], &m, 1) && m.op == WaitBatch && m.n == 8 && !m.error);
    return m;
}
// Timer callbacks must still wake a worker when all guest threads are asleep.
static void full_pool_batch(void) {
    Channel *ch = channels;
    ch->pending = (Message){.op = WaitBatch, .n = ThreadLimit * 16};
    for (unsigned slot = 0; slot < ThreadLimit; slot++)
        encode(ch->pending.data + slot * 16 + 8, 8, ~0ul);
    Message q = {.op = PoolDeadline, .value = 1};
    CHECK(!pool_watch_request(0, &q, monotonic));
    u64 limit = ~0ul;
    int input = -1;
    service_waiters(0, &limit, &input);
    Message reply;
    CHECK(packet(Read, ch->reply[0], &reply, 1) && reply.op == WaitBatch &&
          reply.c == PoolTimerReady && !reply.n && !reply.error && !reply.value);
    clear_pool_watches(0);
}
static void queue_wakes(void) {
    inputs[1][0].message = 0x201;
    key_count[1] = 1;
    input_changes[1] = QsButton;
    CHECK(input_types(1) == QsButton && !poll_queue(QsButton, MsgAvailable).value);
    inputs[0][0].message = 0x200;
    key_count[0] = 1;
    input_changes[0] = QsMove;
    CHECK(!poll_queue(QsKey | QsButton, 0).value);
    CHECK(poll_queue(QsMove, 0).value == 1 && key_count[0] == 1 && !key_head[0]);
    input_changes[0] = 0;
    CHECK(!poll_queue(QsMove, 0).value);
    CHECK(poll_queue(QsMove, MsgAvailable).value == 1);
    Message h = {.op = OpenEvent, .a = 0, .b = 1, .c = 2};
    object_request(0, &h);
    CHECK(h.value && lookup(0, h.value)->sync->signaled);
    wait_sets[0][7] = (WaitSet){.n = 1, .handles = {h.value}};
    Message r = poll_queue(QsMove, MsgAvailable | MsgObjects);
    CHECK(r.value == 1 && decode(r.data, 4) == WaitTimedOut);
    CHECK(!wait_sets[0][7].n && lookup(0, h.value)->sync->signaled);
    wait_sets[0][7] = (WaitSet){.n = 1, .handles = {h.value}};
    r = poll_queue(QsKey, MsgAvailable | MsgObjects);
    CHECK(r.value == 1 && !decode(r.data, 8) && !lookup(0, h.value)->sync->signaled);
    CHECK(key_count[0] == 1 && key_count[1] == 1 && input_changes[1] == QsButton);
    release_all(0);
    key_count[0] = key_count[1] = input_changes[1] = 0;
}
// Exercise every mixture of ordinary, control and service-port waits
// for one through eight threads, including unaligned expanded records.
static void compact_waits(void) {
    for (unsigned count = 1; count <= ThreadLimit; count++) {
        for (unsigned mask = 0; mask < 1u << count; mask++) {
            Message m = {.op = WaitBatch, .n = count * 16, .a = 1};
            u8 reply[ThreadLimit * 8];
            unsigned omitted = 0;
            for (unsigned i = 0; i < count; ++i) {
                u64 id = i ? SERVICE_PORT_WAIT + i % SystemPorts : CONTROL_WAIT;
                int compact = mask & (1u << i);
                omitted += !!compact;
                encode(m.data + i * 16, 8, id);
                encode(m.data + i * 16 + 8, 8, compact ? ~0ul : 1234ul + i);
                encode(reply + 8 * i, 8, compact ? 0 : 0x12345678abcd0022ul + i);
            }
            Message saved = m;
            CHECK(pack_system_waits(&m) == mask && m.n == (count - omitted) * 16);
            CHECK(system_wait_charge(m.inherit) == omitted);
            unsigned bytes = m.n;
            CHECK(expand_system_waits(&m) && m.n == saved.n);
            for (unsigned j = 0; j < m.n; ++j)
                CHECK(m.data[j] == saved.data[j]);
            pack_wait_results(&m, reply);
            CHECK(m.n == 8 * (count - omitted) && m.n <= bytes);
            CHECK(expand_wait_results(&m, mask, count) && m.n == count * 8);
            for (unsigned j = 0; j < m.n; ++j)
                CHECK(m.data[j] == reply[j]);
        }
    }
    Message invalid = {.op = WaitBatch, .n = 1, .inherit = 1, .data = {SystemPorts + 1}};
    CHECK(!expand_system_waits(&invalid));
    invalid.data[0] = 1;
    invalid.inherit = 3;
    CHECK(!expand_system_waits(&invalid));
    invalid.inherit = 1u << ThreadLimit;
    CHECK(!expand_system_waits(&invalid));
    invalid.inherit = 1;
    invalid.n = 16;
    CHECK(!expand_system_waits(&invalid));
    invalid.n = 8;
    CHECK(!expand_wait_results(&invalid, 1, 1));
    CHECK(!expand_wait_results(&invalid, 2, 2));
    invalid.n = 0;
    CHECK(!expand_wait_results(&invalid, 1, 2));
    invalid = (Message){.op = WaitBatch, .n = 16};
    encode(invalid.data, 8, WAIT_SET_BASE);
    encode(invalid.data + 8, 8, ~0ul);
    CHECK(!pack_system_waits(&invalid) && !invalid.n && invalid.value == 1);
    CHECK(expand_system_waits(&invalid) && invalid.n == 16 && !invalid.value);
    CHECK(decode(invalid.data, 8) == WAIT_SET_BASE && decode(invalid.data + 8, 8) == ~0ul);
    // Exercise all tag bytes, including a deadline with only seven bytes,
    // a hole before the final tag, and two representations of one wait.
    for (unsigned t = 1; t < 256; t++) {
        Message q = {.op = WaitBatch, .value = t};
        if (t & WaitFinite)
            q.n = 8;
        unsigned code = t & ~WaitFinite;
        CHECK(expand_system_waits(&q) == !!(code && code <= WaitClock));
    }
    for (unsigned t = 0; t < 256; t++) {
        Message q = {.op = WaitBatch, .inherit = 1, .value = t};
        CHECK(expand_system_waits(&q) == (t >= WaitControl && t < WaitService + SystemPorts));
    }
    invalid = (Message){.op = WaitBatch, .n = 7, .value = WaitFinite | WaitClock};
    CHECK(!expand_system_waits(&invalid));
    invalid.n = 8;
    encode(invalid.data, 8, ~0ul);
    CHECK(!expand_system_waits(&invalid));
    invalid = (Message){.op = WaitBatch, .value = 1ul << 56};
    CHECK(!expand_system_waits(&invalid));
    invalid = (Message){.op = WaitBatch, .n = 1, .value = 1, .inherit = 1};
    CHECK(!expand_system_waits(&invalid));
    invalid = (Message){.op = WaitBatch, .n = ThreadLimit * 16, .value = 1};
    CHECK(!expand_system_waits(&invalid));
    for (unsigned k = 0; k < WaitFamilies; k++)
        for (unsigned finite = 0; finite < 256; finite++) {
            Message q = {.op = WaitBatch, .n = 16 * ThreadLimit};
            unsigned bytes = 0;
            for (unsigned i = 0; i < ThreadLimit; ++i) {
                u64 id = wait_bases[(i + k) % WaitFamilies] + i;
                u64 end = (finite & (1u << i)) ? 0x1234567800000000ul + i : ~0ul;
                bytes += end != ~0ul ? 8 : 0;
                encode(q.data + i * 16, 8, id);
                encode(q.data + i * 16 + 8, 8, end);
            }
            Message original = q;
            CHECK(!pack_system_waits(&q) && q.n == bytes);
            CHECK(expand_system_waits(&q) && q.n == original.n && !q.value);
            for (unsigned j = 0; j < q.n; ++j)
                CHECK(q.data[j] == original.data[j]);
        }
}
// Interleave header-only waits, empty replies, full wake records and a
// following RPC on one pipe. A stray payload must not become the next header.
static void wait_frames(void) {
    int f[2];
    CHECK(!call(Pipe2, f, 0, 0));
    for (unsigned i = 0; i < 8; ++i) {
        unsigned runnable = (i & 1) ? 0x81u : 0;
        Message m = {.op = WaitBatch, .a = i & 1, .b = runnable, .c = (i >> 1) & 1,
                     .n = 32, .error = 0xaabbccddu};
        u64 deadline = i ? ~0ul - i : 0;
        encode(m.data, 8, CONTROL_WAIT);
        encode(m.data + 8, 8, ~0ul);
        encode(m.data + 16, 8, i & 2 ? PORT_WAIT_BASE + 7 : WAIT_SET_BASE + 3);
        encode(m.data + 24, 8, deadline);
        Message copy = m;
        CHECK(pack_system_waits(&m) == 1 && m.n == 8);
        CHECK(packet(Write, f[1], &m, 0));
        Message q;
        memset(&q, 0xcc, sizeof q);
        CHECK(packet(Read, f[0], &q, 0) && q.n == 8 && q.op == WaitBatch &&
              q.error == m.error && q.a == m.a && q.b == m.b && q.c == m.c &&
              q.inherit == 1 && q.value == m.value && expand_system_waits(&q));
        CHECK(q.n == copy.n);
        for (unsigned j = 0; j < q.n; ++j)
            CHECK(q.data[j] == copy.data[j]);
        m = (Message){.op = WaitBatch, .n = 8 * ThreadLimit, .notices = 1, .error = 7};
        CHECK(packet(Write, f[1], &m, 1));
        // Read exactly the header to check the wire size independently.
        CHECK(exact(Read, f[0], &q, PacketHead) && q.op == WaitBatch && q.n == m.n);
        CHECK(packet(Write, f[1], &m, 1));
        memset(q.data, 0xee, m.n);
        CHECK(packet(Read, f[0], &q, 1) && q.op == WaitBatch && q.n == m.n &&
              !q.value && q.notices == 1 && q.error == 7);
        for (unsigned j = 0; j < q.n; ++j)
            CHECK(!q.data[j]);
        m.value = 1u << i;
        encode(m.data + 8 * i, 8, 0xfeed0000ul + i);
        CHECK(packet(Write, f[1], &m, 1));
        CHECK(packet(Read, f[0], &q, 1) && m.value == q.value && q.n == m.n &&
              decode(q.data + 8 * i, 8) == 0xfeed0000ul + i);
    }
    Message m = {.op = WaitBatch, .n = ThreadLimit * 16};
    memset(m.data, 0x9b, m.n);
    CHECK(packet(Write, f[1], &m, 0));
    Message q = {0};
    CHECK(packet(Read, f[0], &q, 0) && q.n == m.n);
    for (unsigned i = 0; i < m.n; ++i)
        CHECK(q.data[i] == m.data[i]);
    m.n++;
    CHECK(!packet(Write, f[1], &m, 0));
    m.n = ThreadLimit * 8 + 8;
    CHECK(!packet(Write, f[1], &m, 1));
    m.n = 8;
    m.b = 1u << ThreadLimit;
    CHECK(!packet(Write, f[1], &m, 0));
    m.a = 1u << (ThreadLimit + 2);
    CHECK(exact(Write, f[1], &m, PacketHead) && !packet(Read, f[0], &q, 0));
    m = (Message){.op = Timestamp};
    CHECK(packet(Write, f[1], &m, 0) && packet(Read, f[0], &q, 0) && q.op == Timestamp);
    CHECK(!call(Close, f[0], 0, 0) && !call(Close, f[1], 0, 0));
}
static void finite_waits(void) {
    Channel *ch = channels;
    Message event = {.op = OpenEvent}, from = {.op = OpenEvent};
    object_request(0, &event);
    object_request(0, &from);
    CHECK(event.value && from.value && event.value != from.value);
    static const struct {
        u32 timeout, mode, expected;
        int signal, ready;
    } cases[] = {{0, 0, WaitTimedOut, 0, 0},         {0xffffffffu, RetainSet, WaitTimedOut, 0, 0},
                 {0, RetainSet, WaitTimedOut, 0, 0}, // absolute deadline already known
                 {1, RetainSet, WaitTimedOut, 0, 0}, {0xfffffffeu, RetainSet, WaitTimedOut, 1, 0},
                 {123, RetainSet, 0, 0, 1},          {123, InterruptSet, WaitIoCompletion, 0, 1},
                 {123, RetainSet, WaitFailed, 1, 0}};
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        const typeof(*cases) *t = cases + i;
        int retained = t->mode == RetainSet && t->expected == WaitTimedOut;
        int finite = retained && t->timeout && t->timeout != 0xffffffffu;
        lookup(0, event.value)->sync->signaled = t->ready;
        lookup(0, from.value)->sync->signaled = 0;
        Message *q = &ch->pending;
        *q = (Message){.op = t->signal ? SignalWait : BeginWait,
                       .a = 2,
                       .n = 4,
                       .value = t->signal ? from.value : 0,
                       .c = t->mode,
                       .wait_ms = t->timeout,
                       .error = 41};
        encode(q->data, 4, t->expected == WaitFailed ? 0 : event.value);
        ch->budget = (Allowance){.left = 6};
        u64 before = monotonic();
        handle_request(0);
        u64 after = monotonic();
        Message reply;
        CHECK(packet(Read, ch->reply[0], &reply, 1) && reply.value == t->expected && !reply.n &&
              reply.a == 2);
        CHECK(reply.error == (t->expected == WaitFailed ? 6u : 41u));
        CHECK(ch->budget.spent == 5u + finite && ch->budget.left == 1u - finite);
        CHECK(wait_sets[0][2].n == (unsigned)retained);
        CHECK(lookup(0, from.value)->sync->signaled == (t->signal && t->expected != WaitFailed));
        CHECK(lookup(0, event.value)->sync->signaled == (t->expected == WaitIoCompletion));
        if (finite) {
            u64 end = (u64)reply.c << 32 | reply.b;
            u64 delta = t->timeout * 1000000ul;
            CHECK(end >= before + delta && end <= after + delta);
        } else {
            CHECK(!reply.b && reply.c == t->mode);
        }
        wait_sets[0][2] = (WaitSet){0};
    }
    release_all(0);
    ch->budget = (Allowance){0};
}
static void wait_tag_wakes(void) {
    Channel *ch = channels;
    Message event = {.op = OpenEvent, .b = 1};
    object_request(0, &event);
    CHECK(event.value);
    wait_sets[0][3] = (WaitSet){.n = 1, .handles = {event.value}};
    // An auto-reset event, a clock, and a raw message waiter coexist.
    Message *q = &ch->pending;
    *q = (Message){.op = WaitBatch, .a = 1, .n = 48};
    encode(q->data, 8, WAIT_SET_BASE + 3);
    encode(q->data + 8, 8, ~0ul);
    encode(q->data + 32, 8, MSG_WAIT_BASE | MsgAvailable | 7);
    encode(q->data + 40, 8, ~0ul);
    CHECK(!pack_system_waits(q) && q->n == 24);
    ch->budget = (Allowance){.left = 25};
    handle_request(0);
    CHECK(!ch->budget.left && ch->budget.spent == 25 && q->n == 48 && !q->value);
    u64 limit = ~0ul;
    int input = -1;
    service_waiters(0, &limit, &input);
    Message m;
    CHECK(packet(Read, ch->reply[0], &m, 1) && m.op == WaitBatch && m.n == 24 && m.value == 3);
    CHECK(!decode(m.data, 8) && decode(m.data + 8, 8) == WaitTimedOut);
    CHECK(!wait_sets[0][3].n && !lookup(0, event.value)->sync->signaled);
    release_all(0);
    ch->budget = (Allowance){0};
}
static void timed_proof(void) {
    u32 flag = 0;
    poll_permission = &flag;
    clients = 2;
    installer_only = 1;
    net_host.active = InstallerPort + 1;
    net_host.claimed = 1;
    channels[0].pending.op = NetworkQuery;
    Message w = {.op = WaitBatch, .a = 1, .b = 2, .n = 48};
    encode(w.data, 8, CONTROL_WAIT);
    encode(w.data + 8, 8, ~0ul);
    encode(w.data + 24, 8, 350);
    encode(w.data + 32, 8, WAIT_SET_BASE + 1);
    encode(w.data + 40, 8, 320);
    CHECK(pack_system_waits(&w) == 1 && expand_system_waits(&w) && w.inherit == 1);
    CHECK(!timed_poll_hint(0, &w, 300) && !timed_poll_hint(1, &w, 320));
    w.a = 0;
    CHECK(!timed_poll_hint(1, &w, 300));
    w.a = 1;
    w.c = 1;
    CHECK(!timed_poll_hint(1, &w, 300));
    w.c = 0;
    w.n = 0;
    CHECK(!timed_poll_hint(1, &w, 300));
    w.n = sizeof timed_probe.records + 16;
    CHECK(!timed_poll_hint(1, &w, 300));
    remember_timed_probe(&w);
    CHECK(!timed_probe.left);
    w.n = 47;
    CHECK(!timed_poll_hint(1, &w, 300));
    w.n = 48;
    armed_timers = 1;
    CHECK(!timed_poll_hint(1, &w, 300));
    armed_timers = 0;
    const u64 other[] = {NET_WAIT_BASE, PIPE_WAIT_BASE, SERVICE_PORT_WAIT, CONTROL_WAIT};
    for (unsigned j = 0; j < sizeof other / sizeof *other; ++j) {
        encode(w.data + 16, 8, other[j]);
        CHECK(!timed_poll_hint(1, &w, 300) && !flag);
    }
    encode(w.data + 16, 8, 0);
    CHECK(timed_poll_hint(1, &w, 300) == TimedPollHint && flag);
    u64 limit = 310;
    check_timed_poll(305, &limit);
    CHECK(limit == 310 && flag);
    limit = ~0ul;
    check_timed_poll(319, &limit);
    CHECK(limit == 320 && flag);
    remember_timed_probe(&w);
    w.n -= 16;
    CHECK(!reuse_timed_probe(&w));
    w.n += 16;
    ++w.c;
    CHECK(!reuse_timed_probe(&w));
    --w.c;
    ++w.data[40];
    CHECK(!reuse_timed_probe(&w));
    --w.data[40];
    for (unsigned j = 0; j < TimedPollRechecks; ++j)
        CHECK(reuse_timed_probe(&w));
    CHECK(!reuse_timed_probe(&w));
    remember_timed_probe(&w);
    check_timed_poll(320, &limit);
    CHECK(!flag && !poll_due && !reuse_timed_probe(&w));
    CHECK(timed_poll_hint(1, &w, 300));
    Message t = {.op = Timestamp, .inherit = 1, .value = 319};
    refresh_idle(1, &t);
    CHECK(t.inherit && flag);
    t.value++;
    refresh_idle(1, &t);
    CHECK(!flag);
    CHECK(timed_poll_hint(1, &w, 300));
    t.notices = 1;
    refresh_idle(1, &t);
    CHECK(!flag && !t.inherit);
    CHECK(timed_poll_hint(1, &w, 300));
    channels[0].pending.op = 0;
    check_timed_poll(305, &limit);
    CHECK(!flag && !poll_due);
    poll_permission = 0;
    net_host.claimed = net_host.active = installer_only = clients = 0;
}
static void idle_proof(void) {
    Channel *ch = channels;
    Message w = {.op = WaitBatch, .a = 1, .b = 1, .n = 16};
    encode(w.data, 8, WAIT_SET_BASE + 3);
    encode(w.data + 8, 8, ~0ul);
    u64 key = idle_poll_key(&w);
    CHECK(key);
    clients = 1;
    CHECK(isolated_poll(0, &w));
    for (unsigned op = 1; op <= LastRequest; ++op)
        CHECK(passive_rpc(op) == (op == FileTimeNow || op == Timestamp ||
                                   op == ReadMedia || op == ReadPackage));
    Message keep = {.op = ReadMedia, .inherit = 1};
    refresh_idle(0, &keep);
    CHECK(keep.inherit);
    keep.value = 5;
    refresh_idle(0, &keep);
    CHECK(!keep.inherit);
    keep = (Message){.op = Timestamp, .inherit = 1, .notices = 1};
    refresh_idle(0, &keep);
    CHECK(!keep.inherit);
    keep = (Message){.op = Timestamp, .inherit = 1};
    desktop = 1;
    refresh_idle(0, &keep);
    CHECK(!keep.inherit);
    CHECK(!isolated_poll(0, &w));
    desktop = 0;
    armed_timers = 1;
    keep = (Message){.op = FileTimeNow, .inherit = 1};
    refresh_idle(0, &keep);
    CHECK(!keep.inherit && !isolated_poll(0, &w));
    armed_timers = 0;
    w.a = 0;
    CHECK(!idle_poll_key(&w));
    w.a = 1;
    w.n = 32;
    encode(w.data + 16, 8, CONTROL_WAIT);
    encode(w.data + 24, 8, ~0ul);
    CHECK(idle_poll_key(&w) && idle_poll_key(&w) != key);
    encode(w.data + 16, 8, PORT_WAIT_BASE);
    CHECK(idle_poll_key(&w) && idle_poll_key(&w) != key);
    encode(w.data + 24, 8, ~0ul - 1);
    CHECK(!idle_poll_key(&w));
    encode(w.data + 24, 8, ~0ul);
    const u64 external[] = {0,          KEY_WAIT_BASE, NET_WAIT_BASE, PIPE_WAIT_BASE, MSG_WAIT_BASE,
                            WINDOW_WAIT};
    for (unsigned i = 0; i < sizeof external / sizeof *external; i++) {
        encode(w.data + 16, 8, external[i]);
        CHECK(!idle_poll_key(&w));
    }
    w.n = 16;
    clients = 2;
    CHECK(!isolated_poll(0, &w) && !isolated_poll(1, &w));
    installer_only = 1;
    net_host.active = InstallerPort + 1;
    net_host.claimed = 1;
    CHECK(!isolated_poll(1, &w));
    ch->pending.op = NetworkQuery;
    CHECK(!isolated_poll(0, &w) && isolated_poll(1, &w));
    keep = (Message){.op = ReadPackage, .inherit = 1};
    refresh_idle(1, &keep);
    CHECK(keep.inherit);
    net_host.requester = 1;
    refresh_idle(1, &keep);
    CHECK(!keep.inherit);
    net_host.requester = 0;
    net_host.claimed = net_host.active = installer_only = 0;
    clients = 1;
    Message event = {.op = OpenEvent};
    object_request(0, &event);
    CHECK(event.value);
    wait_sets[0][3] = (WaitSet){.n = 1, .handles = {event.value}};
    for (unsigned i = 0; i < 2; i++) {
        if (i) {
            Message signal = {.op = Signal, .value = event.value};
            object_request(0, &signal);
            CHECK(signal.value);
        }
        ch->pending = w;
        ch->budget = (Allowance){.left = 1};
        CHECK(!pack_system_waits(&ch->pending));
        handle_request(0);
        u64 limit = ~0ul;
        int input = -1;
        service_waiters(0, &limit, &input);
        Message response;
        CHECK(packet(Read, ch->reply[0], &response, 1));
        CHECK(response.b == !i && response.value == i && response.n == 8);
    }
    CHECK(!wait_sets[0][3].n && !lookup(0, event.value)->sync->signaled);
    release_all(0);
    ch->budget = (Allowance){0};
    clients = 0;
}
static void usage_lines(void) {
    UsageLine line = {0};
    usage_number(&line, "first=", 0);
    usage_number(&line, " last=", ~0ul);
    usage_text(&line, "\n");
    static const char expect[] = "first=0 last=18446744073709551615\n";
    CHECK(line.used == sizeof expect - 1);
    for (unsigned i = 0; i < sizeof expect; i++)
        CHECK(line.text[i] == expect[i]);
    line.used = 0;
    usage_text(&line, "inchiki: usage installer");
    static const char *const labels[] = {" elapsed-ns=", " user-us=", " system-us=", " maxrss-kib=",
                                         " issued=", " signal="};
    for (unsigned i = 0; i < sizeof labels / sizeof *labels; i++)
        usage_number(&line, labels[i], ~0ul);
    usage_text(&line, "\n");
    CHECK(line.used < Chunk && !line.text[line.used] && line.text[line.used - 1] == '\n');
}
static void session_notifications(u64 a, u64 b) {
    unsigned before = clients;
    clients = 2;
    CHECK(!desk[0].count && !desk[1].count);
    Message m = {.op = WatchSession, .value = b, .a = 1};
    CHECK(deliver(0, &m) == 5 && !m.value);
    m = (Message){.op = WatchSession, .value = a, .a = 1, .b = 2};
    CHECK(deliver(0, &m) == 87 && !m.value);
    m = (Message){.op = WatchSession, .value = a, .a = 1};
    CHECK(!deliver(0, &m) && m.value);
    m = (Message){.op = WatchSession, .value = a, .a = 1, .b = 7};
    CHECK(!deliver(0, &m) && m.value);
    m = (Message){.op = WatchSession, .value = a};
    CHECK(!deliver(0, &m) && desk[0].session_watches == 1);
    m = (Message){.op = WatchSession, .value = b, .a = 1, .b = 1};
    CHECK(!deliver(1, &m) && m.value);
    desk[1].count = PostedLimit;
    CHECK(!session_change(RemoteConnect, 23) && !desk[0].count);
    desk[1].count = 0;
    CHECK(session_change(RemoteConnect, 24));
    m = (Message){.op = WatchSession, .value = b};
    CHECK(!deliver(1, &m) && !desk[1].session_watches);
    CHECK(session_change(RemoteDisconnect, 25));
    CHECK(desk[0].count == 2 && desk[1].count == 1);
    for (unsigned slot = 0; slot < 2; ++slot) {
        CHECK(input_changes[slot] & QsPosted);
        for (unsigned step = 0; step < 2 - slot; ++step) {
            m = (Message){.op = ReceiveWindow, .value = slot ? b : a};
            CHECK(!deliver(slot, &m) && m.value == 2 && m.a == 0x2b1 && m.b == 24 + step &&
                  m.n == 16 && decode(m.data, 8) == 3 + step && decode(m.data + 8, 8) == 1);
        }
        CHECK(!desk[slot].count);
        input_changes[slot] &= ~QsPosted;
    }
    m = (Message){.op = WatchSession, .value = a};
    CHECK(!deliver(0, &m) && m.value);
    m = (Message){.op = WatchSession, .value = a};
    CHECK(deliver(0, &m) == 87 && !m.value);
    clients = before;
}
void boot(void) {
    usage_lines();
    compact_waits();
    wait_frames();
    Channel *source = channels;
    CHECK(call(Pipe2, source->reply, 0, 0) == 0);
    timed_proof();
    idle_proof();
    full_pool_batch();
    queue_wakes();
    finite_waits();
    wait_tag_wakes();
    Message m = {.op = PublishWindow, .a = 2, .n = 1};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = PublishWindow, .a = 0, .n = 2};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = PublishWindow, .a = 128, .n = 128};
    CHECK(deliver(0, &m) == 87);
    m = (Message){
        .op = PublishWindow, .a = 2, .n = 14, .data = {'A', 0, 1, 0xc0, 1, 5, 0, 0, 0, 0x84}};
    CHECK(deliver(0, &m) == 87);
    m = (Message){
        .op = PublishWindow, .a = 2, .n = 14, .data = {'A', 0, 0, 0, 0, 5, 0, 0, 0, 0x84}};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = PublishWindow,
                  .a = 2,
                  .n = 14,
                  .b = ThreadLimit,
                  .data = {'A', 0, 1, 0xc0, 0, 5, 0, 0, 0, 0x84}};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = PublishWindow,
                  .a = 2,
                  .n = 14,
                  .value = 4,
                  .data = {'A', 0, 1, 0xc0, 0, 5, 0, 0, 0, 0x84}};
    CHECK(deliver(0, &m) == 87 && !desk[0].id);
    u64 sender = announce(0), receiver = announce(1);
    CHECK(sender != receiver);
    session_notifications(sender, receiver);
    saved_positions(sender);
    test_geometry(sender, receiver);
    test_order(sender, receiver);
    test_focus_state(sender, receiver);
    m = (Message){.op = SearchWindow, .a = 2, .c = 3, .n = 4, .data = {'a', 0, 0xe5, 0x65}};
    CHECK(!deliver(1, &m) && m.value == receiver);
    m = (Message){.op = SearchWindow, .value = receiver, .c = 1, .a = 2, .n = 2, .data = {'A', 0}};
    CHECK(!deliver(0, &m) && m.value == sender);
    m = (Message){.op = SearchWindow, .value = sender};
    CHECK(!deliver(1, &m) && !m.value);
    m = (Message){.op = SearchWindow, .value = (1ull << 32) | receiver};
    CHECK(deliver(0, &m) == 1400 && !m.value);
    m = (Message){.op = IdentifyWindow, .value = receiver};
    CHECK(!deliver(0, &m) && m.value == guest_tid(guest_pid(1), 1) && m.b == guest_pid(1));
    CHECK(m.c == 1);
    m = (Message){.op = PublishEncoding, .value = receiver};
    CHECK(deliver(0, &m) == 5 && desk[1].ansi);
    m = (Message){.op = PublishEncoding, .value = receiver, .a = 2};
    CHECK(deliver(1, &m) == 87 && desk[1].ansi);
    m = (Message){.op = PublishEncoding, .value = receiver, .n = 1};
    CHECK(deliver(1, &m) == 87 && desk[1].ansi);
    m = (Message){.op = PublishEncoding, .value = receiver};
    CHECK(!deliver(1, &m) && m.value == 1);
    m = (Message){.op = IdentifyWindow, .value = receiver, .c = 1};
    CHECK(!deliver(0, &m) && !m.c);
    m = (Message){.op = IdentifyWindow, .value = sender, .c = 1};
    CHECK(!deliver(1, &m) && !m.c && m.b == guest_pid(0));
    m = (Message){.op = ReadCaption, .value = receiver};
    CHECK(!deliver(0, &m) && m.n == 2 && decode(m.data, 2) == 0x65e5);
    for (unsigned op = RetireWindow; op <= ReceiveWindow; op++)
        if (op == RetireWindow || op == ReceiveWindow || op == RenameWindow) {
            m = (Message){.op = op, .value = receiver};
            CHECK(deliver(0, &m) == 5);
        }
    m = (Message){.op = PostWindow, .value = receiver, .a = CopyWindowData, .n = 16};
    CHECK(deliver(0, &m) == 1159);
    m = (Message){.op = SendWindow, .value = receiver, .a = CopyWindowData, .n = 15};
    CHECK(deliver(0, &m) == 87);
    m = (Message){
        .op = SendWindow, .value = receiver, .a = CopyWindowData, .n = 17 + WindowPayload};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = SendWindow, .value = receiver, .a = CopyWindowData, .n = 16};
    encode(m.data, 8, receiver);
    CHECK(deliver(0, &m) == 1400);
    m = (Message){.op = SendWindow, .value = receiver, .a = 12, .n = 16};
    CHECK(deliver(0, &m) == 50);
    const u32 scalar[] = {16, 0x100, 0x102, 0x200, 0x201, 0x202, 0x204, 0x205};
    for (unsigned i = 0; i < sizeof scalar / sizeof *scalar; i++) {
        m = (Message){.op = PostWindow, .value = receiver, .a = scalar[i], .n = 16};
        encode(m.data, 8, 0x65e5);
        encode(m.data + 8, 8, 0x640026);
        CHECK(!deliver(0, &m) && m.value && !delivery_deferred);
        m = (Message){.op = ReceiveWindow, .value = receiver};
        CHECK(!deliver(1, &m) && m.value == 2 && m.a == scalar[i] && m.n == 16);
        CHECK(decode(m.data, 8) == 0x65e5 && decode(m.data + 8, 8) == 0x640026);
    }
    m = (Message){.op = PostWindow, .value = receiver, .a = 12, .n = 16};
    CHECK(deliver(0, &m) == 1159); // WM_SETTEXT contains a pointer.
    m = (Message){.op = PostWindow, .value = receiver, .a = 0x102, .n = 17};
    CHECK(deliver(0, &m) == 50 && !window_pending(1));
    for (unsigned i = 0; i <= PostedLimit; i++) {
        m = (Message){.op = PostWindow, .value = receiver, .a = 0x8000 + i, .n = 16};
        encode(m.data, 8, ~(u64)i);
        CHECK(deliver(0, &m) == (i == PostedLimit ? 1816u : 0u));
    }
    // Coalesce updates while full. A new writer's unpublished formats
    // must not change the count captured at the previous close.
    clients = 2;
    desk[1].clip_listener = 1;
    clip.changed = 1;
    announce_clipboard();
    CHECK(desk[1].clip_deferred && desk[1].count == PostedLimit);
    clip.count = 4;
    clip.changed = 1;
    announce_clipboard();
    clip.open = 1;
    clip.count = 2;
    clip.changed = 1;
    announce_clipboard();
    CHECK(desk[1].clip_deferred && clip.changed && desk[1].count == PostedLimit);
    Message *pending = &source->pending;
    *pending = (Message){
        .op = SendWindow, .value = receiver, .a = CopyWindowData, .n = 16 + WindowPayload};
    encode(pending->data, 8, sender);
    pending->data[15 + WindowPayload] = 42;
    CHECK(!deliver(0, pending) && delivery_deferred && sent[1].deadline == 5123000000ul);
    m = (Message){.op = AnswerWindow, .value = 1};
    CHECK(deliver(1, &m) == 87);
    m = (Message){.op = ReceiveWindow, .value = receiver, .a = 1};
    CHECK(!deliver(1, &m) && m.value == 1 && m.n == 16 + WindowPayload);
    CHECK(decode(m.data, 8) == sender && m.data[15 + WindowPayload] == 42);
    m = (Message){.op = ReceiveWindow, .value = receiver, .a = 1};
    CHECK(!deliver(1, &m) && !m.value && !m.n);
    m = (Message){.op = AnswerWindow, .value = 0x11223344};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = SendWindow, .value = sender, .a = 0x8001, .n = 16};
    CHECK(deliver(1, &m) == 1131);
    m = (Message){.op = AnswerWindow, .value = 0xffffffeeddccbbaaul};
    CHECK(!deliver(1, &m) && m.value == 1 && !sent[1].deadline);
    CHECK(packet(Read, source->reply[0], &m, 1) && m.op == SendWindow && !m.n && !m.error &&
          m.value == 0xffffffeeddccbbaaul);
    for (unsigned i = 0; i < PostedLimit; i++) {
        m = (Message){.op = ReceiveWindow, .value = receiver};
        CHECK(!deliver(1, &m) && m.value == 2 && m.a == 0x8000 + i &&
              decode(m.data, 8) == ~(u64)i && m.b == 123);
    }
    m = (Message){.op = ReceiveWindow, .value = receiver};
    CHECK(!deliver(1, &m) && m.value == 2 && m.a == 0x31d && m.n == 16 &&
          decode(m.data, 8) == 4 && !decode(m.data + 8, 8));
    CHECK(!desk[1].clip_deferred && !window_pending(1));
    clip.open = clip.count = 0;
    announce_clipboard();
    m = (Message){.op = ReceiveWindow, .value = receiver};
    CHECK(!deliver(1, &m) && m.value == 2 && m.a == 0x31d && !decode(m.data, 8));
    desk[1].clip_listener = 0;
    clients = 0;
    CHECK(!window_pending(1));
    m = (Message){.op = ListWindows};
    CHECK(!deliver(0, &m) && m.value && m.n == 8);
    u32 first = decode(m.data, 4), second = decode(m.data + 4, 4);
    CHECK((first == sender && second == receiver) || (first == receiver && second == sender));
    m = (Message){.op = ListWindows, .n = 1};
    CHECK(deliver(0, &m) == 87 && !m.n);
    Message timed = {.op = SendWindow, .value = receiver, .a = 0x8123, .b = 1, .c = 5, .n = 16};
    m = timed;
    m.c = 5001;
    CHECK(deliver(0, &m) == 87 && !delivery_deferred);
    m = timed;
    m.c = 0;
    CHECK(deliver(0, &m) == 1460 && !delivery_deferred && !window_pending(1));
    m = timed;
    m.inherit = 1;
    CHECK(deliver(0, &m) == 87 && !delivery_deferred);
    // Expiry before delivery, expiry after delivery, and successful zero LRESULT.
    *pending = timed;
    CHECK(!deliver(0, pending) && delivery_deferred && sent[1].deadline == 128000000);
    expire_window(1, 127999999);
    CHECK(window_pending(1));
    m = (Message){.op = ReceiveWindow, .value = receiver};
    CHECK(!desk_request(1, &m, 128000000, &delivery_deferred) && !m.value && !window_pending(1));
    CHECK(packet(Read, source->reply[0], &m, 1) && !m.inherit && !m.value && m.error == 1460);
    *pending = timed;
    CHECK(!deliver(0, pending) && delivery_deferred);
    m = (Message){.op = ReceiveWindow, .value = receiver};
    CHECK(!deliver(1, &m) && m.value == 1);
    expire_window(1, 128000000);
    CHECK(!sent[1].sender && sent[1].issued && !sent[1].deadline);
    CHECK(packet(Read, source->reply[0], &m, 1) && !m.inherit && !m.value && m.error == 1460);
    m = timed;
    CHECK(deliver(0, &m) == 1131 && !delivery_deferred);
    m = (Message){.op = AnswerWindow, .value = 0x9876};
    CHECK(!deliver(1, &m) && m.value && !sent[1].issued);
    m = (Message){.op = AnswerWindow};
    CHECK(deliver(1, &m) == 87);
    *pending = timed;
    pending->a = 0;
    CHECK(!deliver(0, pending) && delivery_deferred);
    m = (Message){.op = ReceiveWindow, .value = receiver};
    CHECK(!deliver(1, &m) && m.value == 1 && !m.a);
    m = (Message){.op = AnswerWindow};
    CHECK(!desk_request(1, &m, 127999999, &delivery_deferred) && m.value);
    CHECK(packet(Read, source->reply[0], &m, 1) && m.inherit && !m.value && !m.error);
    *pending = (Message){.op = SendWindow, .value = receiver, .a = 0x8888, .n = 16};
    CHECK(!deliver(0, pending) && delivery_deferred);
    retire_window(1, 1);
    CHECK(packet(Read, source->reply[0], &m, 1) && m.op == SendWindow && !m.value &&
          m.error == 1400);
    CHECK(announce(1) != receiver);
    m = (Message){.op = SearchWindow, .value = receiver};
    CHECK(deliver(0, &m) == 1400 && !m.value);
    m = (Message){.op = ReadCaption, .value = receiver};
    CHECK(deliver(0, &m) == 1400);
    test_panels();
    quit(0);
}
