// Exercise broker requests directly, including combinations no well-formed
// user32 call should issue. The only wire output is the broker's own P6.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *why, u64 code) {
    say(why);
    hex(code);
    quit(254);
}
#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr))                                                                               \
            fail(#expr, __LINE__);                                                                 \
    } while (0)
static Framebuffer storage;
static u64 ids[ClientLimit];
static u64 request(unsigned caller, Message m, unsigned expected) {
    int deferred;
    CHECK(desk_request(caller, &m, 100, &deferred) == expected && !deferred);
    return m.value;
}
static void create(unsigned i) {
    Message m = {.op = PublishWindow,
                 .a = 2,
                 .b = i,
                 .n = 16,
                 .data = {'X', 0, 'a' + i, 0, 1, 0xc0, 0, 5, 0, 0, 0, 0x84}};
    ids[i] = request(i, m, 0);
    CHECK(ids[i] && desk_owner(ids[i]) == i);
    CHECK(request((i + 1) % ClientLimit, (Message){.op = IdentifyWindow, .value = ids[i]}, 0) ==
          guest_tid(guest_pid(i), i));
}
static Message placement(unsigned i, int x, int y, unsigned flags) {
    return (Message){
        .op = MovePopup, .value = ids[i], .a = pair16(x, y), .b = pair16(236, 344), .c = flags};
}
static void place(unsigned i, int x, int y, unsigned flags) {
    Message m = placement(i, x, y, flags);
    CHECK(!request((i + 1) % ClientLimit, m, 5));
    CHECK(request(i, m, 0));
}
static u64 related(u64 id, unsigned cmd) {
    return request(2, (Message){.op = RelatedPopup, .a = cmd, .value = id}, 0);
}
static u64 hit(int x, int y) {
    return request(1, (Message){.op = HitPopup, .a = x, .b = y}, 0);
}
static void check_order(const char *slots) {
    unsigned n = 0;
    while (slots[n])
        n++;
    u64 first = n ? ids[slots[0] - '0'] : 0, last = n ? ids[slots[n - 1] - '0'] : 0;
    CHECK(related(DesktopHandle, 5) == first);
    for (unsigned i = 0; i < n; i++) {
        u64 h = ids[slots[i] - '0'];
        CHECK(related(h, 0) == first && related(h, 1) == last);
        CHECK(related(h, 2) == (i + 1 < n ? ids[slots[i + 1] - '0'] : 0));
        CHECK(related(h, 3) == (i ? ids[slots[i - 1] - '0'] : 0));
    }
}
static unsigned color(unsigned i) {
    return 0x122335 + 0x171513 * i;
}
static unsigned pixel(int x, int y) {
    return decode(pixel_at(workspace_pixels, x, y), 3);
}
static void check_carets(void) {
    // Slots 0 and 3 overlap exactly, 3 in front. No request can
    // mutate a neighbour's plane or draw through its higher Z order.
    Message box = {.op = UpdateCaret, .value = ids[0], .a = CaretShown, .n = CaretBytes};
    pack_caret(box.data, &(CaretBox){-1, -1, 3, 2, 0});
    CHECK(!request(3, box, 5));
    CHECK(request(0, box, 0));
    CHECK(pixel(50, 20) == color(3));
    box.value = ids[3];
    CHECK(request(3, box, 0));
    CHECK(pixel(50, 20) == (color(3) ^ 0xffffff) && pixel(52, 21) == (color(3) ^ 0xffffff));
    CHECK(pixel(53, 20) == color(3) && pixel(50, 22) == color(3));
    CHECK(decode(surface_at(frames->visible, 3, 0, 0), 3) == color(3));
    Message info = {.op = ReadGuiThread, .a = desk[3].thread, .c = 1};
    int defer;
    CHECK(!desk_request(1, &info, 100, &defer) && !defer && info.n == CaretBytes);
    CHECK(info.value == ids[3] && info.c == 1 && decode(info.data, 4) == 0xffffffff &&
          decode(info.data + 12, 4) == 2);
    box.n--;
    CHECK(!request(3, box, 87));
    box.n++;
    box.a = 4;
    CHECK(!request(3, box, 87));
    box.a = CaretShown;
    pack_caret(box.data, &(CaretBox){5, 6, 4, 7, 0});
    CHECK(!request(3, box, 87));
    CHECK(pixel(50, 20) == (color(3) ^ 0xffffff));
    pack_caret(box.data, &(CaretBox){0x7ffffffb, 0x7ffffffb, 0x7fffffff, 0x7fffffff, 0});
    CHECK(request(3, box, 0) && pixel(50, 20) == color(3));
    pack_caret(box.data, &(CaretBox){-2147483647 - 1, -2147483647 - 1, 0, 0, 0});
    CHECK(!request(3, box, 87));
    pack_caret(box.data, &(CaretBox){-2147483647 - 1, -2147483647 - 1, -1, -1, 0});
    CHECK(request(3, box, 0) && pixel(50, 20) == color(3));
    Message child = {.op = UpdateCaret,
                     .value = ids[3],
                     .a = CaretShown,
                     .b = ChildBase + ChildLimit * 3 + 1,
                     .n = 2 * CaretBytes};
    pack_caret(child.data, &(CaretBox){1, 1, 6, 9, 0});
    pack_caret(child.data + CaretBytes, &(CaretBox){36, 16, 38, 21, 0});
    CHECK(request(3, child, 0) && pixel(86, 36) == (color(3) ^ 0xffffff) &&
          pixel(88, 36) == color(3));
    info = (Message){.op = ReadGuiThread, .a = desk[3].thread, .c = 1};
    CHECK(!desk_request(1, &info, 100, &defer) && info.value == ids[3] && info.a == child.b &&
          info.n == CaretBytes && decode(info.data, 4) == 1 && decode(info.data + 8, 4) == 6);
    child.b -= ChildLimit;
    CHECK(!request(3, child, 5));
    child.b = ChildBase + ChildSpan;
    CHECK(!request(3, child, 5));
    child.b = ChildBase + ChildLimit * 3;
    child.n = CaretBytes;
    CHECK(!request(3, child, 87));
    child.n = 2 * CaretBytes;
    pack_caret(child.data + CaretBytes, &(CaretBox){10, 10, 16, 18, 0});
    CHECK(!request(3, child, 87) && pixel(86, 36) == (color(3) ^ 0xffffff));
    pack_caret(child.data + CaretBytes, &(CaretBox){0});
    CHECK(request(3, child, 0) && pixel(86, 36) == color(3));
    box.n = box.a = 0;
    CHECK(request(3, box, 0));
    box.value = ids[0];
    CHECK(request(0, box, 0));
}
static void z_order(void) {
    for (unsigned i = 0; i < ClientLimit; i++) {
        create(i);
        place(i, 50, 20, PopupVisible);
        solid_rect(i, &frames->views[i][0], 0, 0, 236, 344, color(i));
        publish_workspace(i);
    }
    check_order("3210");
    check_carets();
    CHECK(pixel(50, 20) == color(3) && hit(50, 20) == ids[3]);
    CHECK(hit(285, 363) == ids[3] && hit(286, 363) == DesktopHandle && !hit(-1, 42));
    place(3, 50, 20, PopupVisible | LowerPopup);
    check_order("2103");
    CHECK(hit(100, 100) == ids[2] && pixel(100, 100) == color(2));
    place(2, 50, 20, PopupVisible | PopupDisabled);
    CHECK(hit(100, 100) == ids[1] && pixel(100, 100) == color(2));
    place(2, 50, 20, 0);
    check_order("2103");
    CHECK(hit(100, 100) == ids[1] && pixel(100, 100) == color(1));
    place(0, 50, 20, PopupVisible | RaisePopup | ActivatePopup);
    CHECK(foreground() == 0);
    check_order("0213");
    Message m = {.op = PromotePopup, .value = ids[3], .a = 1};
    CHECK(!request(3, m, 5));
    input_wait.owner = 4;
    input_wait.delivered = input_wait.press = 1;
    input_wait.until = 101;
    CHECK(request(3, m, 0) && foreground() == 3 && desk[0].deactivate);
    CHECK(!request(3, m, 5));
    check_order("3021");
    CHECK(pixel(55, 28) == color(3));
    // Old and foreign handles cannot retire or move a replacement.
    u64 old = ids[0];
    m = (Message){.op = RetireWindow, .value = old};
    CHECK(!request(3, m, 5) && request(0, m, 0));
    check_order("321");
    CHECK(!request(0, (Message){.op = RelatedPopup, .value = old}, 1400));
    create(0);
    CHECK(old != ids[0] && !request(0, m, 1400));
    check_order("0321");
    place(0, 50, 20, PopupVisible);
    CHECK(!decode(surface_at(frames->visible, 0, 5, 8), 3));
    CHECK(!decode(surface_at(frames->painted, 0, 5, 8), 3));
    solid_rect(0, &frames->views[0][0], 0, 0, 236, 344, color(0));
    publish_workspace(0);
    CHECK(pixel(55, 28) == color(0));
}
static void step_window(unsigned action, unsigned expected) {
    unsigned prior = keyboard_owner - 1;
    queue_input((u8[]){SwitchRecord, action, 0, 0}, 41);
    CHECK(foreground() == expected && popup_order[0] == expected);
    CHECK(input_wait.owner == expected + 1 && !input_wait.press && !input_wait.delivered);
    CHECK(input_types(expected) & QsSend);
    CHECK(key_count[expected] == 1 && desk[prior].deactivate && !desk[expected].deactivate);
    CHECK(pixel(100, 80) == color(expected) && hit(100, 80) == ids[expected]);
    int fresh;
    InputEvent e = take_input(expected, &fresh);
    CHECK(fresh && e.message == GainedForeground && e.wp == ids[expected] && e.time == 41);
    CHECK(input_wait.delivered && !input_wait.press);
    // A real selection cannot authorize a forged WM_MOUSEACTIVATE path.
    Message click = {.op = PromotePopup, .a = 1, .value = ids[expected]};
    CHECK(!request(expected, click, 5));
    CHECK(!request(prior, (Message){.op = PromotePopup, .value = ids[prior]}, 5));
    input_done(expected);
    CHECK(!input_wait.owner);
    queue_input((u8[]){0, 'A' + expected}, 42);
    CHECK(key_count[expected] == 1);
    e = take_input(expected, &fresh);
    CHECK(fresh && !e.message && e.wp == 'A' + expected);
}
static void switching(void) {
    input_wait.owner = 0;
    for (unsigned i = 0; i < ClientLimit; i++)
        place(i, 50, 20, PopupVisible);
    select_foreground(3);
    step_window(SwitchNext, 0);
    step_window(SwitchNext, 1);
    step_window(SwitchNext, 2);
    step_window(SwitchNext, 3);
    step_window(SwitchPrevious, 2);
    step_window(SwitchPrevious, 1);
    place(0, 50, 20, 0);
    place(3, 50, 20, PopupVisible | PopupDisabled);
    step_window(SwitchPrevious, 2);
    // Do not disturb a drag. This includes the interval between a button
    // transition and receipt of the client's SetCapture request.
    buttons = 1;
    queue_input((u8[]){SwitchRecord, SwitchNext, 0, 0}, 43);
    buttons = 0;
    capture_owner = 3;
    queue_input((u8[]){SwitchRecord, SwitchNext, 0, 0}, 44);
    capture_owner = 0;
    CHECK(foreground() == 2 && !input_wait.owner && !key_count[1]);
    step_window(SwitchNext, 1);
    place(2, 50, 20, 0);
    queue_input((u8[]){SwitchRecord, SwitchNext, 0, 0}, 45);
    CHECK(foreground() == 1 && !input_wait.owner && !key_count[1]);
    place(2, 50, 20, PopupVisible);
    queue_input((u8[]){SwitchRecord, SwitchNext, 0, 0}, 46);
    CHECK(key_count[2] == 1 && input_wait.owner == 3);
    retire_window(2, 1);
    CHECK(!key_count[2] && !input_wait.owner);
    select_foreground(1);
    create(2);
    CHECK(!desk[2].deactivate && !presented[2]);
    place(2, 50, 20, PopupVisible);
    queue_input((u8[]){SwitchRecord, SwitchNext, 0, 0}, 47);
    CHECK(foreground() == 1 && !input_wait.owner && !key_count[2]);
    solid_rect(2, &frames->views[2][0], 0, 0, 236, 344, color(2));
    publish_workspace(2);
    step_window(SwitchNext, 2);
}
static void viewer_command(unsigned action, unsigned slot) {
    u64 start = monotonic();
    queue_input((u8[]){SwitchRecord, action, 0, 0}, 48);
    if (slot == Clients) {
        CHECK(!input_wait.owner);
        for (unsigned i = 0; i < ClientLimit; i++)
            CHECK(!key_count[i]);
        return;
    }
    CHECK(input_wait.owner == slot + 1 && !input_wait.press && !input_wait.delivered);
    CHECK(key_count[slot] == 1 && (input_types(slot) & QsSend));
    // Reproduce a slow WM_ACTIVATE while four minimizations arrive in
    // one batch. A second action must not be routed to the same popup.
    u64 limit = ~0ul;
    CHECK(defer_input_at(start + 170000000ul, &limit) && limit == input_wait.until);
    CHECK(limit <= monotonic() + 2000000000ul && !input_wait.press);
    CHECK(!request(slot, (Message){.op = PromotePopup, .a = 1, .value = ids[slot]}, 5));
    int fresh;
    InputEvent e = take_input(slot, &fresh);
    CHECK(e.message == ViewerCommand && e.wp == ids[slot] && e.position == action && fresh);
    CHECK(input_wait.delivered && !input_wait.press);
    CHECK(!request(slot, (Message){.op = PromotePopup, .a = 1, .value = ids[slot]}, 5));
    CHECK(defer_input_at(start + 170000000ul, &limit));
    input_done(slot);
    CHECK(!defer_input_at(start + 170000000ul, &limit));
}
static void minimize_all(void) {
    Message m = {.op = MovePopup,
                 .a = pair16(Parked, Parked),
                 .b = pair16(IconWidth, IconHeight),
                 .c = PopupIconic | PopupVisible};
    for (unsigned i = 0; i < ClientLimit; ++i)
        place(i, 50, 20, PopupVisible | RaisePopup);
    select_foreground(ClientLimit - 1);
    buttons = 1;
    viewer_command(RequestMinimize, Clients);
    buttons = 0;
    u8 detached[] = {SwitchRecord, CancelTracking, 0, 0};
    queue_input(detached, 0);
    CHECK(!input_wait.owner);
    capture_owner = 1;
    viewer_command(RequestMaximize, Clients);
    queue_input(detached, 0);
    CHECK(input_wait.owner == 1 && !input_wait.press && key_count[0] == 1);
    int fresh;
    InputEvent cancel = take_input(0, &fresh);
    CHECK(fresh && cancel.message == 0x1f && !cancel.wp);
    input_done(0);
    capture_owner = 0;
    viewer_command(RequestMaximize, ClientLimit - 1);
    for (unsigned k = ClientLimit; k; --k) {
        unsigned i = k - 1;
        CHECK(foreground() == i);
        viewer_command(RequestMinimize, i);
        m.value = ids[i];
        CHECK(!request((i + 1) % ClientLimit, m, 5));
        CHECK(request(i, m, 0));
        CHECK(!popup_shown[i] && popup_state[i] == (PopupVisible | PopupIconic));
        CHECK(hit(80, 40) == (i ? ids[i - 1] : DesktopHandle));
        CHECK(!request(i, (Message){.op = PromotePopup, .value = ids[i]}, 5));
        if (i)
            CHECK(keyboard_owner == i && desk[i - 1].activate && !desk[i - 1].deactivate);
    }
    CHECK(!keyboard_owner && foreground() == Clients);
    u64 limit = ~0ul;
    input_wait.owner = 1;
    input_wait.until = 49;
    CHECK(!defer_input_at(49, &limit) && !input_wait.owner);
    viewer_command(RequestMinimize, Clients);
    viewer_command(RequestMaximize, Clients);
    // Exclude hidden and disabled windows, even if still iconic.
    m.value = ids[0];
    m.c = PopupIconic;
    CHECK(request(0, m, 0));
    m.value = ids[1];
    m.c = PopupIconic | PopupVisible | PopupDisabled;
    CHECK(request(1, m, 0));
    viewer_command(RequestRestore, 2);
    CHECK(keyboard_owner == 3 && request(3, (Message){.op = ReadGuiThread}, 0) == ids[2]);
    place(2, 50, 20, PopupVisible | RaisePopup | ActivatePopup);
    CHECK(foreground() == 2 && !desk[2].activate && !desk[2].deactivate);
    // Coordinates reserved for the shell must agree with the iconic bit.
    m.c = PopupVisible;
    CHECK(!request(1, m, 87));
    m = placement(1, 50, 20, PopupVisible | PopupIconic);
    CHECK(!request(1, m, 87));
    m.c |= PopupZoomed;
    CHECK(!request(1, m, 87));
    for (unsigned i = 0; i < ClientLimit; i++) {
        place(i, 50, 20, PopupVisible);
        solid_rect(i, &frames->views[i][0], 0, 0, 236, 344, color(i));
        publish_workspace(i);
    }
}
static void edges(void) {
    // Equal local coordinates in both backing planes must remain private.
    place(0, -235, -343, PopupVisible);
    place(1, 1023, -343, PopupVisible);
    place(2, -235, 383, PopupVisible);
    place(3, 1023, 383, PopupVisible);
    for (unsigned i = 0; i < 4; i++) {
        int x = 1023 * (i % 2), y = 383 * (i / 2);
        CHECK(hit(x, y) == ids[i] && pixel(x, y) == color(i));
        CHECK(!hit(i % 2 ? 1024 : -1, y));
        CHECK(!hit(x, i / 2 ? 384 : -1));
        CHECK(decode(surface_at(frames->visible, i, 20, 20), 3) == color(i));
    }
    solid_rect(2, &frames->views[2][0], 235, 0, 236, 1, 0xdeadbe);
    publish_workspace(3);
    CHECK(pixel(0, 383) == color(2));
    publish_workspace(2);
    CHECK(pixel(0, 383) == 0xdeadbe && pixel(1023, 383) == color(3));
}
static u8 reference_screen[LargeFrame];
static void shadows(void) {
    // Four independent windows, adjacent shadows. All 24 permutations
    // must yield identical pixels, including the overlap at x=510..513.
    for (unsigned i = 0; i < ClientLimit; i++)
        place(i, 16 + 252 * i, 20, PopupVisible);
    memcpy(reference_screen, workspace_pixels, RgbLength);
    unsigned checks = 0;
    for (unsigned n = 0; n < 256; n++) {
        unsigned mask = 0;
        for (unsigned k = 0; k < 4; k++) {
            unsigned i = (n >> (2 * k)) & 3;
            mask |= 1u << i;
            order_popup(i, 1);
        }
        if (mask != 15)
            continue;
        compose();
        for (unsigned k = 0; k < RgbLength; k += 16)
            CHECK(same_block(workspace_pixels + k, reference_screen + k));
        checks++;
    }
    CHECK(checks == 24);
    // A shadow reaching the *body* of another window is Z dependent.
    place(1, 257, 20, PopupVisible | RaisePopup);
    CHECK(pixel(257, 60) == color(1));
    place(0, 16, 20, PopupVisible | RaisePopup);
    CHECK(pixel(257, 60) != color(1) && hit(257, 60) == ids[1]);
}
// Give every client the full monitor in turn. A resize can occur
// between drawing and publication. The two versions must stay distinct
// across both directions of the overlapping in-place row copy.
static void spans(void) {
    for (unsigned i = 0; i < ClientLimit; i++) {
        Message m = {.op = MovePopup,
                     .value = ids[i],
                     .b = pair16(1024, 384),
                     .c = PopupVisible | RaisePopup};
        CHECK(surface_stride(i) == 3 * 256);
        unsigned other = (i + 1) % ClientLimit;
        u64 saved = decode(surface_at(frames->visible, other, 0, 0), 3);
        unsigned old = decode(surface_at(frames->visible, i, 18, 300), 3);
        unsigned ink = 0x55ddef + i;
        solid_rect(i, &frames->views[i][0], 18, 300, 19, 301, ink);
        CHECK(!request(other, m, 5));
        frames->open_views[i] = 1;
        CHECK(!request(i, m, 170));
        frames->open_views[i] = 0;
        CHECK(request(i, m, 0));
        CHECK(pixel(18, 300) == old && surface_stride(i) == 3072);
        CHECK(!pixel(236, 300) && !pixel(1023, 383) && hit(1023, 383) == ids[i]);
        solid_rect(i, &frames->views[i][0], 511, 0, 1024, 384, 0xdeadfe);
        publish_workspace(i);
        CHECK(pixel(18, 300) == ink && pixel(511, 0) == 0xdeadfe && pixel(1023, 383) == 0xdeadfe);
        CHECK(pixel(512, 300) == 0xdeadfe && !pixel(510, 300));
        m.b = pair16(1025, 384);
        CHECK(!request(i, m, 87) && surface_stride(i) == 3072);
        m.b = pair16(513, 301);
        CHECK(request(i, m, 0) && surface_stride(i) == 3 * 544);
        CHECK(pixel(18, 300) == ink && pixel(512, 300) == 0xdeadfe);
        m.b = pair16(1024, 384);
        CHECK(request(i, m, 0));
        CHECK(pixel(512, 300) == 0xdeadfe && !pixel(513, 300) && !pixel(512, 301));
        m.b = pair16(236, 344);
        CHECK(request(i, m, 0) && pixel(18, 300) == ink);
        CHECK(decode(surface_at(frames->visible, other, 0, 0), 3) == saved);
    }
}
// A broker must verify dimensions, styles, title and owner even if a
// worker skips every check in USER. Use an empty caption (no font needed).
static void application_menu(void) {
    Message bar = {
        .op = SetWindowBar, .value = ids[0], .a = 1, .n = 5, .data = {1, LabelSub, 1, 'A', 0}};
    CHECK(!request(1, bar, 5));
    Message malformed = bar;
    malformed.n--;
    CHECK(!request(0, malformed, 87));
    malformed = bar;
    malformed.data[4] = 0xd8;
    CHECK(!request(0, malformed, 87));
    malformed = bar;
    malformed.data[1] = 0x80;
    CHECK(!request(0, malformed, 87));
    malformed = bar;
    malformed.data[2] = LabelUnits + 1;
    CHECK(!request(0, malformed, 87));
    frames->open_views[0] = 1;
    CHECK(!request(0, bar, 170) && !popup_styles[0].bar);
    frames->open_views[0] = 0;
    CHECK(request(0, bar, 0) && popup_styles[0].bar);
    PopupBox r = popup_client(0);
    CHECK(r.y == 76 && r.h == 216 && pixel(128, 76) == color(3));
    CHECK(pixel(128, 75) != color(3));
    CHECK(frame_hit(popup_styles[0], popup_boxes[0], 0, 138, 63) == HitMenu);
    Message drop = {.op = SetMenuPanel,
                    .value = ids[0],
                    .a = 1,
                    .b = 1,
                    .n = 7,
                    .data = {2, LabelChecked, 1, 'A', 0, LabelDivider, 0}};
    CHECK(!request(1, drop, 5));
    capture_owner = 0;
    CHECK(!request(0, drop, 5));
    capture_owner = 1;
    drop.b = 2;
    CHECK(!request(0, drop, 87));
    drop.b = 1;
    drop.a = 2;
    CHECK(!request(0, drop, 87));
    drop.a = 1;
    CHECK(request(0, drop, 0) && dropped.owner == 1 && pixel(130, 78) != color(3));
    // Each child must be opened from its selected, enabled popup. A
    // bad intermediate row cannot replace the last complete snapshot.
    CHECK(dropped.path.count == 1);
    Message hint = {.op = SetMenuPanel,
                    .value = ids[0],
                    .a = 1,
                    .b = 1,
                    .n = 11,
                    .data = {1, 0, 4, 'A', 0, '\t', 0, 'A', 0, 'A', 0}};
    // Accelerator hints require both label and shortcut, exactly one
    // separator, and a popup. Rejected packets leave the display intact.
    for (unsigned i = 3; i <= 9; i += 2) {
        malformed = hint;
        malformed.data[i] = '\t';
        if (i != 5)
            CHECK(!request(0, malformed, 87));
    }
    malformed = hint;
    malformed.op = SetWindowBar;
    malformed.b = 0;
    CHECK(!request(0, malformed, 87));
    CHECK(request(0, hint, 0));
    const MenuLabel *row = dropped.path.panes[0].labels.items;
    CHECK(row->hint == 2 && row->hint_width == 16 && !row->units[1] && row->units[2] == 'A');
    Message deep = {.op = SetMenuPanel, .value = ids[0], .a = 1, .b = 1, .c = DropDepth - 1};
    for (unsigned i = 0; i < DropDepth; i++) {
        if (i)
            deep.data[deep.n++] = 1;
        deep.data[deep.n++] = 1;
        deep.data[deep.n++] = i + 1 < DropDepth ? LabelSub : 0;
        deep.data[deep.n++] = 1;
        deep.data[deep.n++] = 'A';
        deep.data[deep.n++] = 0;
    }
    CHECK(request(0, deep, 0) && dropped.path.count == DropDepth);
    deep.data[deep.n++] = 0;
    CHECK(!request(0, deep, 87) && dropped.path.count == DropDepth);
    CHECK(request(0, drop, 0) && dropped.path.count == 1);
    Message chain = {
        .op = SetMenuPanel,
        .value = ids[0],
        .a = 1,
        .b = 1,
        .c = 2,
        .n = 17,
        .data = {1, LabelSub, 1, 'A', 0, 1, 1, LabelSub, 1, 'A', 0, 1, 1, 0, 1, 'A', 0}};
    for (unsigned short_n = 0; short_n < chain.n; short_n++) {
        malformed = chain;
        malformed.n = short_n;
        CHECK(!request(0, malformed, 87) && dropped.path.count == 1);
    }
    malformed = chain;
    malformed.c = DropDepth;
    CHECK(!request(0, malformed, 87) && dropped.path.count == 1);
    malformed = chain;
    malformed.data[5] = 0;
    CHECK(!request(0, malformed, 87));
    malformed.data[5] = 2;
    CHECK(!request(0, malformed, 87));
    malformed = chain;
    malformed.data[7] |= LabelDisabled;
    CHECK(!request(0, malformed, 87));
    malformed.data[7] = 0;
    CHECK(!request(0, malformed, 87));
    CHECK(!request(1, chain, 5));
    CHECK(request(0, chain, 0) && dropped.path.count == 3);
    CHECK(dropped.path.panes[2].box.x == dropped.path.panes[1].box.x + 135);
    CHECK(pixel(410, 78) != color(3));
    CHECK(!request(0, (Message){.op = SetWindowMenu, .value = ids[0], .a = MenuMask, .c = 1}, 5));
    CHECK(!request(1, (Message){.op = SetMenuPanel, .value = ids[0]}, 5));
    CHECK(request(0, (Message){.op = SetMenuPanel, .value = ids[0]}, 0));
    CHECK(!dropped.owner && pixel(130, 78) == color(3));
    // Shrinking then removing the menu must not expose old pixels.
    CHECK(request(0, (Message){.op = SetWindowBar, .value = ids[0]}, 0));
    CHECK(!window_bars[0].count && popup_client(0).y == 56 && !pixel(128, 291));
    // A context panel has no bar. It still requires exclusive pointer
    // capture, keyboard ownership and a valid, completely decoded anchor.
    Message pop = {.op = SetMenuPanel,
                   .value = ids[0],
                   .a = ContextPanel,
                   .b = 1,
                   .n = 10,
                   .data = {200, 0, 144, 0, DropRight | DropBottom, 1, 0, 1, 'A', 0}};
    CHECK(!request(1, pop, 5));
    capture_owner = 0;
    CHECK(!request(0, pop, 5));
    capture_owner = 1;
    for (unsigned size = 0; size < pop.n; size++) {
        malformed = pop;
        malformed.n = size;
        CHECK(!request(0, malformed, 87) && !dropped.owner);
    }
    malformed = pop;
    malformed.data[4] |= DropCenter;
    CHECK(!request(0, malformed, 87) && !dropped.owner);
    malformed.data[4] = 128;
    CHECK(!request(0, malformed, 87) && !dropped.owner);
    CHECK(request(0, pop, 0) && bar_visible(0));
    const PopupBox *rect = &dropped.path.panes[0].box;
    CHECK(rect->x == 62 && rect->y == 109 && rect->w == 138 && rect->h == 35);
    pop.data[4] = DropCenter | DropMiddle;
    CHECK(request(0, pop, 0) && rect->x == 131 && rect->y == 127);
    pop.data[0] = pop.data[1] = pop.data[2] = pop.data[3] = 255;
    CHECK(request(0, pop, 0) && rect->x == 0 && rect->y == 0);
    pop.data[1] = pop.data[3] = 127;
    CHECK(request(0, pop, 0) && rect->x + rect->w == Tiles * Width && rect->y + rect->h == Height);
    CHECK(request(0, (Message){.op = SetMenuPanel, .value = ids[0]}, 0) && !dropped.owner);
}
static void framed(void) {
    FrameStyle style = frame_style(StandardWindow, 0);
    Message open = {.op = PublishWindow,
                    .a = 2,
                    .n = WindowClassBytes + 2,
                    .data = {'Q', 0, 1, 0xc0, 0, 5},
                    .c = pair16(120, 25),
                    .inherit = pair16(320, 275)};
    CHECK(!request(0, open, 87));
    encode(open.data + 6, 4, style.style | 0x40000000); // WS_CHILD is local
    CHECK(!request(0, open, 87));
    encode(open.data + 6, 4, style.style);
    encode(open.data + 10, 4, 0x80000); // unsupported layered style
    CHECK(!request(0, open, 87));
    encode(open.data + 10, 4, style.extended);
    Message malformed = open;
    malformed.n -= 8;
    CHECK(!request(0, malformed, 87));
    malformed = open;
    malformed.inherit = pair16(320, 0);
    CHECK(!request(0, malformed, 87));
    malformed.inherit = pair16(1041, 400);
    CHECK(!request(0, malformed, 87));
    ids[0] = request(0, open, 0);
    CHECK(ids[0]);
    CHECK(!request(1, (Message){.op = RenameWindow, .value = ids[0]}, 5));
    CHECK(!request(0, (Message){.op = RenameWindow, .value = ids[0], .n = 1}, 87));
    Message pos = placement(0, 120, 25, PopupVisible);
    pos.b = open.inherit;
    CHECK(request(0, pos, 0));
    PopupBox r = popup_client(0);
    CHECK(r.x == 128 && r.y == 56 && r.w == 304 && r.h == 236);
    solid_rect(0, &frames->views[0][0], 0, 0, 1024, 384, color(3));
    publish_workspace(0);
    CHECK(pixel(128, 56) == color(3) && pixel(431, 291) == color(3));
    CHECK(pixel(127, 56) != color(3) && pixel(128, 55) != color(3) && pixel(432, 56) != color(3));
    CHECK(hit(120, 25) == ids[0] && hit(125, 27) == ids[0] && hit(119, 25) == DesktopHandle);
    unsigned inactive = pixel(157, 40);
    CHECK(request(0, (Message){.op = PromotePopup, .value = ids[0]}, 0));
    CHECK(pixel(157, 40) != inactive && pixel(128, 56) == color(3));
    // The broker authorizes a menu over other views.
    Message panel = {
        .op = SetWindowMenu, .value = ids[0], .a = MenuMask, .b = pair16(32767, 32767), .c = 1};
    static const u8 tiny[8 + FontRecord] = {'I', 'B', 'F', '1', 1, 0, 0, 0, 'A', 0, 0, 0, 8};
    font_data = tiny;
    font_length = sizeof tiny;
    validate_font();
    CHECK(!request(1, panel, 5) && !request(0, panel, 5));
    capture_owner = 1;
    panel.a |= 1u << 19;
    CHECK(!request(0, panel, 87));
    panel.a = 1u | 2u << 8;
    CHECK(!request(0, panel, 87));
    panel.a = MenuMask | (DividerRow + 1) << 16;
    CHECK(!request(0, panel, 87) && !shown_menu.owner);
    panel.a = MenuMask | (CloseRow + 1) << 16;
    CHECK(request(0, panel, 0) && shown_menu.owner == 1);
    PopupBox bounds = shown_menu.panel.rect;
    CHECK(bounds.x + bounds.w == Tiles * Width && bounds.y + bounds.h == Height);
    CHECK(menu_row(&shown_menu.panel, bounds.x + 1, Height - MenuPadding - 1, 0) == CloseRow + 1);
    panel.c = 0;
    CHECK(!request(0, panel, 87) && !request(1, panel, 5));
    panel.a = MenuMask;
    panel.b = 0;
    CHECK(request(0, panel, 0) && !shown_menu.owner && pixel(128, 56) == color(3));
    application_menu();
    capture_owner = 0;
    font_data = 0;
    font_length = 0;
    // No forged extent may reach adjacent storage.
    pos.b = pair16(1041, 400);
    CHECK(!request(0, pos, 87));
    pos.b = pair16(1040, 424);
    CHECK(!request(0, pos, 87));
    pos.b = pair16(16, 200);
    CHECK(!request(0, pos, 87));
    pos.b = pair16(1040, 400);
    pos.a = pair16(-8, -8);
    pos.c |= PopupZoomed;
    CHECK(request(0, pos, 0));
    r = popup_client(0);
    CHECK(!r.x && r.y == 23 && r.w == 1024 && r.h == 361);
    CHECK(pixel(0, 23) == color(3) && pixel(0, 22) != color(3) && !pixel(1023, 383));
    // The 39-pixel frame consumes the client height. Keep its row
    // stride through a dialog and never expose stale pixels on growth.
    pos.c = PopupVisible | PopupDisabled;
    pos.b = pair16(136, 39);
    CHECK(request(0, pos, 0) && !client_height(0) && client_width(0) == 120);
    CHECK(request(0, (Message){.op = SuspendOwner, .value = ids[0]}, 0));
    CHECK(request(0, (Message){.op = RestoreOwner, .value = ids[0]}, 0));
    CHECK(!client_height(0) && surface_stride(0) == packed_stride(120));
    pos.b = pair16(136, 40);
    CHECK(request(0, pos, 0) && client_height(0) == 1);
    CHECK(!decode(surface_at(frames->painted, 0, 90, 0), 3));
    retire_window(0, 1);
    CHECK(!keyboard_owner && !presented[0] && !titles[0].count && !popup_styles[0].style);
}
static void owned_dialog(void) {
    create(1);
    place(1, 0, 0, PopupVisible);
    create(0);
    place(0, 30, 20, PopupVisible | RaisePopup);
    solid_rect(0, &frames->views[0][0], 0, 0, 236, 344, color(3));
    publish_workspace(0);
    u64 root = ids[0];
    Message caret = {.op = UpdateCaret, .value = root, .a = CaretShown, .n = CaretBytes};
    pack_caret(caret.data, &(CaretBox){40, 60, 42, 70, 0});
    CHECK(request(0, caret, 0) && pixel(70, 80) == (color(3) ^ 0xffffff));
    Message park = {.op = SuspendOwner, .value = root, .b = 1u | (1u << 31)};
    Message restore = park;
    restore.op = RestoreOwner;
    CHECK(!request(0, park, 170));
    place(0, 30, 20, PopupVisible | PopupDisabled);
    CHECK(!request(1, park, 5));
    frames->open_views[0] = 2;
    CHECK(!request(0, park, 170));
    frames->open_views[0] = 0;
    change_region(&frames->views[0][0].update, 2, 4, 20, 14, 1);
    change_region(&frames->views[0][32].update, 1, 3, 5, 6, 1);
    CHECK(request(0, park, 0) && !published_carets[0].drawn.flags &&
          frames->saved_views[0] == (2ul | (1ul << 32)));
    CHECK(!in_region(&frames->views[0][0].update, 3, 6));
    CHECK(hit(70, 80) == DesktopHandle && pixel(70, 80) == color(3));
    CHECK(!request(1, restore, 5));
    CHECK(!request(0, placement(0, 0, 0, PopupVisible), 170));
    create(0);
    CHECK(root != ids[0] && related(ids[0], 4) == root && !related(root, 6) &&
          related(root, 7) == root);
    CHECK(related(ids[0], 2) == root && related(root, 3) == ids[0] && !related(root, 4));
    CHECK(request(1, (Message){.op = IdentifyWindow, .value = root}, 0) ==
          guest_tid(guest_pid(0), 0));
    place(0, 120, 20, PopupVisible | RaisePopup);
    CHECK(related(root, 6) == ids[0]);
    solid_rect(0, &frames->views[0][0], 0, 0, 236, 344, color(1));
    publish_workspace(0);
    CHECK(pixel(70, 80) == color(3) && pixel(136, 80) == color(1));
    CHECK(hit(70, 80) == DesktopHandle && hit(136, 80) == ids[0]);
    Message huge = placement(0, 0, 0, PopupVisible);
    huge.b = pair16(1024, 384);
    CHECK(!request(0, huge, 170) && !request(0, restore, 170));
    retire_window(0, 0);
    CHECK(!request(0, (Message){.op = RestoreOwner, .value = root}, 5));
    CHECK(request(0, restore, 0) && popup_disabled[0] && !frames->saved_views[0]);
    CHECK(!related(root, 6) && related(root, 7) == root);
    CHECK(pixel(136, 80) == color(3) && pixel(70, 80) == (color(3) ^ 0xffffff));
    CHECK(request(0, (Message){.op = UpdateCaret, .value = root}, 0) && pixel(70, 80) == color(3));
    CHECK(in_region(&frames->views[0][0].update, 3, 6));
    CHECK(in_region(&frames->views[0][32].update, 2, 4));
    CHECK(request(0, park, 0));
    retire_window(0, 1);
    CHECK(!suspended[0].id && !frames->modal[0] && !modal_shield[0].w);
    CHECK(hit(70, 80) == ids[1]);
    retire_window(1, 1);
}
// Drive the notification area through the same owner checks as a request
// received by the broker. Include malformed frames that the PE side rejects.
static u32 tray_call(unsigned owner, unsigned action, unsigned id, unsigned fields, u32 parameter) {
    Message m = {
        .op = TrayRequest, .a = action, .b = id, .c = fields, .value = ids[owner], .n = TrayHeader};
    encode(m.data, 4, parameter);
    return tray_request(owner, &m);
}
static void check_tray(void) {
    create(0);
    create(1);
    const unsigned cb = 0x8041, id = 0x8123;
    int x = Tiles * Width - TrayGap - TrayCell, y = Height - TrayGap - TrayCell;
    unsigned saved = pixel(x, y);
    // A private window ID cannot be used on another worker's channel.
    Message bad = {.op = TrayRequest, .a = TrayAdd, .value = ids[1], .b = id, .n = TrayHeader};
    CHECK(tray_request(0, &bad) == 1400);
    bad.value = ids[0];
    bad.c = TrayPicture;
    bad.n = TrayPacket - 1;
    CHECK(tray_request(0, &bad) == 87 && !tray_items[0].window && pixel(x, y) == saved);
    CHECK(tray_call(0, TrayAdd, id, TrayMessage, 0x100) == 87);
    CHECK(!tray_call(0, TrayAdd, id, TrayMessage, cb));
    CHECK(tray_call(0, TrayAdd, id, TrayMessage, cb + 1) == 183);
    CHECK(tray_call(0, TrayChange, id, TrayMessage, 0xc001) == 87 && tray_items[0].callback == cb);
    CHECK(tray_call(0, TrayVersion, id, 0, 2) == 50 && !tray_items[0].version);
    CHECK(!tray_call(0, TrayVersion, id, 0, 4));
    CHECK(!tray_call(1, TrayAdd, id, TrayMessage, cb + 1));
    CHECK(!tray_call(1, TrayVersion, id, 0, 3));
    CHECK(!tray_call(0, TrayAdd, 65536, 0, 0));
    CHECK(tray_call(0, TrayVersion, 65536, 0, 4) == 50);
    CHECK(tray_call(0, TrayAdd, 5, 0, 0) == 1816);
    CHECK(!tray_call(0, TrayRemove, 65536, 0, 0));
    CHECK(tray_call(0, TrayRemove, 65536, 0, 0) == 1168);
    CHECK(tray_x(0) == x && tray_x(1) == x - TrayCell);
    cursor_position = pair16(x, y);
    CHECK(tray_hit() == 1 && tray_input(MovePointer, 10));
    for (unsigned i = 1; i < 24; i++) {
        cursor_position = pair16(x + i, y + 2);
        CHECK(tray_input(MovePointer, 10 + i));
    }
    DeskWindow *w = desk;
    CHECK(w->count == 1 && !desk[1].count && w->posts[0].time == 33 &&
          decode(w->posts[0].parameters, 8) == cursor_position);
    CHECK(tray_input(LeftDown, 34) && tray_input(LeftUp, 35));
    static const u32 calls[] = {0x200, 0x201, 0x202, 0x400};
    CHECK(w->count == 4 && !desk[1].count);
    for (unsigned i = 0; i < 4; i++) {
        DeskPost *p = w->posts + i;
        CHECK(p->code == cb && decode(p->parameters, 8) == cursor_position &&
              decode(p->parameters + 8, 8) == ((id << 16) | calls[i]));
    }
    cursor_position = pair16(x - 1, y);
    CHECK(tray_hit() == 2 && tray_input(RightDown, 36) && tray_input(RightUp, 37));
    CHECK(desk[1].count == 2 && desk[1].posts[1].code == cb + 1 &&
          decode(desk[1].posts[1].parameters, 8) == id &&
          decode(desk[1].posts[1].parameters + 8, 8) == 0x205);
    capture_owner = 1;
    CHECK(!tray_input(LeftDown, 38) && !tray_buttons && !tray_pressed);
    capture_owner = 0;
    CHECK(tray_input(LeftDown, 39));
    retire_window(1, 1);
    CHECK(!tray_items[1].window && !tray_pressed && tray_input(LeftUp, 40));
    CHECK(w->count == 4 && !tray_buttons);
    cursor_position = pair16(x, y);
    CHECK(tray_input(RightDown, 41));
    CHECK(tray_input(CancelPointer, 42) && !tray_pressed && !tray_buttons);
    CHECK(tray_input(RightUp, 43) && w->count == 5);
    retire_window(0, 1);
    CHECK(!tray_hit() && !tray_hot && pixel(x, y) == saved);
}
static void check_tray_keys(void) {
    static const u8 start[] = {SwitchRecord, FocusNotification, 0, 0};
    static const u8 cancel[] = {SwitchRecord, CancelTracking, 0, 0};
    const unsigned id = 0x3607;
    create(0);
    create(1);
    unsigned active = keyboard_owner;
    queue_input(start, 100);
    CHECK(!tray_selected);
    CHECK(!tray_call(0, TrayAdd, id, TrayMessage, 0x8031));
    CHECK(!tray_call(1, TrayAdd, id, TrayMessage, 0x8032));
    CHECK(!tray_call(0, TrayVersion, id, 0, 4));
    CHECK(!tray_call(1, TrayVersion, id, 0, 3));
    CHECK(tray_call(0, TrayFocus, id, 0, 0) == 5);
    capture_owner = 2;
    queue_input(start, 101);
    CHECK(!tray_selected);
    capture_owner = 0;
    queue_input(start, 102);
    CHECK(tray_selected == 1);
    unsigned x = tray_x(0), y = tray_y();
    CHECK(pixel(x + 1, y + 1) == 0x88ddff); // Little-endian load of the RGB bytes.
    // No foreground window receives a letter, text commit or a shortcut.
    queue_input((u8[]){1, 'a'}, 103);
    queue_input((u8[]){TextRecord, 0, 0x71, 0x67}, 104);
    queue_input((u8[]){StrokeRecord, WithControl, 'S', 0}, 105);
    CHECK(!key_count[0] && !key_count[1] && !input_wait.owner);
    queue_input((u8[]){1, 37}, 106);
    CHECK(tray_selected == 2 && !desk[1].count);
    queue_input((u8[]){0, 13}, 107);
    CHECK(!tray_selected && tray_return == 2 && desk[1].count == 1 && !desk[0].count);
    DeskPost *p = desk[1].posts;
    CHECK(p->time == 107 && p->code == 0x8032 && decode(p->parameters, 8) == id &&
          decode(p->parameters + 8, 8) == 0x401);
    CHECK(tray_call(0, TrayFocus, id, 0, 0) == 5);
    CHECK(!tray_call(1, TrayFocus, id, 0, 0) && tray_selected == 2 && !tray_return);
    CHECK(tray_call(1, TrayFocus, id, 0, 0) == 5);
    queue_input((u8[]){0, 39}, 108);
    CHECK(tray_selected == 1);
    u32 original = cursor_position;
    queue_input((u8[]){0, 32}, 109);
    p = desk[0].posts;
    CHECK(desk[0].count == 1 && p->time == 109 && p->code == 0x8031);
    CHECK(decode(p->parameters, 8) == pair16(x, y) &&
          decode(p->parameters + 8, 8) == ((id << 16) | 0x401) && original == cursor_position);
    CHECK(!tray_call(0, TrayFocus, id, 0, 0));
    queue_input((u8[]){StrokeRecord, WithShift, 0x79, 0}, 110);
    CHECK(!tray_selected && tray_return == 1 && desk[0].count == 2 &&
          decode(p[1].parameters + 8, 8) == ((id << 16) | 0x7b));
    queue_input(cancel, 111);
    CHECK(!tray_return && tray_call(0, TrayFocus, id, 0, 0) == 5);
    CHECK(!tray_call(1, TrayVersion, id, 0, 0));
    queue_input(start, 112);
    queue_input((u8[]){1, 36}, 113);
    CHECK(tray_selected == 2);
    desk[1].count = PostedLimit - 1;
    queue_input((u8[]){0, 13}, 114);
    CHECK(tray_selected == 2 && desk[1].count == PostedLimit - 1 && !tray_return);
    desk[1].count = 0;
    queue_input((u8[]){1, 13}, 115);
    CHECK(!tray_selected && tray_return == 2 && desk[1].count == 2 &&
          decode(desk[1].posts[0].parameters + 8, 8) == 0x204 &&
          decode(desk[1].posts[1].parameters + 8, 8) == 0x205);
    CHECK(!tray_call(1, TrayFocus, id, 0, 0));
    CHECK(!tray_call(1, TrayRemove, id, 0, 0) && !tray_selected);
    queue_input(start, 116);
    CHECK(tray_selected == 1);
    queue_input((u8[]){0, 27}, 117);
    CHECK(!tray_selected && keyboard_owner == active && !key_count[0] && !key_count[1]);
    queue_input(start, 118);
    queue_input(cancel, 119);
    CHECK(!tray_selected);
    queue_input(start, 120);
    retire_window(0, 1);
    CHECK(!tray_selected && !tray_return);
    retire_window(1, 1);
}
static Message balloon_message(unsigned owner, unsigned id, unsigned fields, unsigned kind,
                               unsigned first) {
    Message m = {
        .op = TrayRequest, .a = TrayChange, .b = id, .c = TrayInfo | fields, .value = ids[owner]};
    unsigned start = tray_prefix(m.c);
    m.n = start + TrayInfoBytes;
    encode(m.data + 12, 4, kind);
    encode(m.data + start, 2, first);
    encode(m.data + start + 2 * TrayInfoUnits, 2, 'A');
    return m;
}
static void posted_balloon(unsigned owner, unsigned index, unsigned event) {
    DeskWindow *w = desk + owner;
    CHECK(w->count == index + 1);
    DeskPost *p = w->posts + (w->head + index) % PostedLimit;
    CHECK(p->code == 0x8040 + owner &&
          decode(p->parameters + 8, 8) == (owner ? event : (0x255u << 16) | event));
    CHECK(decode(p->parameters, 8) == (owner                   ? 0x255
                                       : event == BalloonClick ? cursor_position
                                                               : 0));
}
static void check_balloons(void) {
    static const u8 font[8 + FontRecord] = {'I', 'B', 'F', '1', 1, 0, 0, 0, 'A', 0, 0, 0, 8};
    const unsigned id = 0x255;
    create(0);
    create(1);
    CHECK(!tray_call(0, TrayAdd, id, TrayMessage, 0x8040));
    CHECK(!tray_call(1, TrayAdd, id, TrayMessage, 0x8041));
    CHECK(!tray_call(0, TrayVersion, id, 0, 4));
    Message first = balloon_message(0, id, 0, 0x11, 'A');
    Message second = balloon_message(1, id, 0, 2, 'A'), m = first;
    CHECK(tray_request(0, &m) == 50 && !tray_count);
    font_data = font;
    font_length = sizeof font;
    validate_font();
    CHECK(tray_call(0, TrayChange, id, TrayRealtime, 0) == 87);
    m = first;
    m.n--;
    CHECK(tray_request(0, &m) == 87);
    m = first;
    encode(m.data + TrayHeader, 2, 0xd800);
    CHECK(tray_request(0, &m) == 50);
    m = first;
    memset(m.data + TrayHeader, 65, 2 * TrayInfoUnits);
    CHECK(tray_request(0, &m) == 87);
    m = first;
    memset(m.data + TrayHeader + 2 * TrayInfoUnits, 65, 2 * TrayTitleUnits);
    CHECK(tray_request(0, &m) == 87 && !tray_count);
    m = balloon_message(0, id, TrayPicture | TrayTip | TrayMessage, 1, 'A');
    CHECK(m.n == TrayWireLimit);
    encode(m.data, 4, 0x8040);
    encode(m.data + TrayPacket + 2, 2, 13);
    encode(m.data + TrayPacket + 4, 2, 10);
    encode(m.data + TrayPacket + 6, 2, 'A');
    CHECK(!tray_request(0, &m) && tray_count == 1 && tray_queue[0] == 1 && tray_deadline);
    posted_balloon(0, 0, BalloonShow);
    CHECK(tray_rows == 2 && tray_lines[1][0] == 'A' && tray_lines[2][0] == 'A');
    u64 expiry = tray_deadline, limit = expiry + 1;
    tray_check_time(expiry - 1, &limit);
    CHECK(limit == expiry && tray_count == 1 && desk[0].count == 1);
    m = balloon_message(0, id, TrayState | TrayMessage, 0x14, 'A');
    encode(m.data, 4, 0x8044);
    encode(m.data + 8, 4, 1);
    CHECK(tray_request(0, &m) == 50 && tray_items[0].callback == 0x8040 && tray_deadline == expiry);
    m = second;
    m.c |= TrayRealtime;
    CHECK(!tray_request(1, &m) && tray_count == 1 && !desk[1].count);
    m = second;
    CHECK(!tray_request(1, &m) && tray_count == 2 && !desk[1].count);
    m = second;
    encode(m.data + TrayHeader + 2, 2, 'A');
    CHECK(!tray_request(1, &m) && tray_count == 2 && tray_notes[1].body[1] == 'A');
    // Expiration while pressed must not open the next owner's notification.
    unsigned focus = keyboard_owner;
    cursor_position = pair16(balloon_left() + 40, tray_y() - 30);
    CHECK(tray_input(LeftDown, 24) && tray_pressed == TraySlots + 1);
    limit = expiry + 5;
    tray_check_time(expiry, &limit);
    posted_balloon(0, 1, BalloonTimeout);
    posted_balloon(1, 0, BalloonShow);
    CHECK(limit == expiry + 5 && tray_deadline > limit && !tray_pressed && tray_buttons);
    CHECK(tray_input(LeftUp, 25) && tray_count == 1 && desk[1].count == 1 && !tray_buttons);
    CHECK(tray_input(LeftDown, 26) && tray_input(LeftUp, 27) && !tray_count && !tray_deadline);
    posted_balloon(1, 1, BalloonClick);
    CHECK(keyboard_owner == focus && !key_count[0] && !key_count[1]);
    m = first;
    CHECK(!tray_request(0, &m));
    posted_balloon(0, 2, BalloonShow);
    CHECK(tray_input(LeftDown, 28) && tray_input(CancelPointer, 29));
    CHECK(tray_input(LeftUp, 30) && desk[0].count == 3);
    CHECK(tray_input(LeftDown, 31) && tray_input(LeftUp, 32));
    posted_balloon(0, 3, BalloonClick);
    m = first;
    CHECK(!tray_request(0, &m));
    m = second;
    CHECK(!tray_request(1, &m));
    m = balloon_message(1, id, 0, 0, 0);
    CHECK(!tray_request(1, &m) && tray_count == 1 && desk[1].count == 2);
    m = balloon_message(0, id, 0, 0, 0);
    CHECK(!tray_request(0, &m) && !tray_count && !tray_deadline);
    posted_balloon(0, 5, BalloonHide);
    m = first;
    CHECK(!tray_request(0, &m));
    CHECK(!tray_call(0, TrayRemove, id, 0, 0) && !tray_deadline);
    posted_balloon(0, 7, BalloonHide);
    // Every queued icon of a retiring owner disappears before promotion.
    CHECK(!tray_call(0, TrayAdd, id, TrayMessage, 0x8040));
    CHECK(!tray_call(0, TrayAdd, id + 1, TrayMessage, 0x8040));
    m = first;
    CHECK(!tray_request(0, &m));
    m = balloon_message(0, id + 1, 0, 0, 'A');
    CHECK(!tray_request(0, &m));
    m = second;
    CHECK(!tray_request(1, &m) && tray_count == 3);
    expiry = tray_deadline;
    m = first;
    m.c |= TrayRealtime;
    CHECK(!tray_request(0, &m) && tray_deadline == expiry && tray_count == 3 && tray_queue[0] == 1);
    retire_window(0, 1);
    CHECK(tray_count == 1 && tray_queue[0] == 2 && tray_deadline);
    posted_balloon(1, 2, BalloonShow);
    // Bound the last visual line independently from the wire length.
    // An omitted title also omits the badge. Hide while still visible.
    m = second;
    for (unsigned i = 0; i + 1 < TrayInfoUnits; i++)
        encode(m.data + TrayHeader + 2 * i, 2, 'A');
    encode(m.data + TrayHeader + 2 * TrayInfoUnits, 2, 0);
    CHECK(!tray_request(1, &m) && tray_rows == BalloonLines && !tray_lines[0][0]);
    CHECK(tray_count == 1 && desk[1].count == 5);
    unsigned chars = 0;
    while (chars < BalloonChars && tray_lines[BalloonLines][chars])
        chars++;
    CHECK(chars >= 3 && chars < BalloonChars);
    for (unsigned i = 1; i <= 3; i++)
        CHECK(tray_lines[BalloonLines][chars - i] == '.');
    m = (Message){.op = TrayRequest,
                  .a = TrayChange,
                  .b = id,
                  .value = ids[1],
                  .n = TrayHeader,
                  .c = TrayState};
    encode(m.data + 4, 4, 1);
    encode(m.data + 8, 4, 1);
    CHECK(!tray_request(1, &m) && !tray_count && !tray_deadline);
    posted_balloon(1, 5, BalloonHide);
    m = second;
    CHECK(tray_request(1, &m) == 50 && !tray_count);
    retire_window(1, 1);
    CHECK(!tray_count && !tray_deadline && !tray_buttons);
    font_data = 0;
    font_length = 0;
}
void boot(void) {
    frames = &storage;
    desktop = wide_screen = workspace = 1;
    setup_planes(ClientLimit);
    workspace_setup();
    z_order();
    switching();
    minimize_all();
    edges();
    shadows();
    spans();
    for (unsigned i = 0; i < ClientLimit; i++)
        retire_window(i, 1);
    check_order("");
    CHECK(!keyboard_owner && !capture_owner && foreground() == Clients);
    CHECK(hit(0, 0) == DesktopHandle && hit(1023, 383) == DesktopHandle);
    framed();
    owned_dialog();
    check_tray();
    check_tray_keys();
    check_balloons();
    quit(0);
}
