// Drive the broker directly, including stale numbers a well-behaved
// guest should never use. Test the pool under real simultaneous pressure.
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
            quit(__LINE__);                                                                        \
    } while (0)
static Message run(unsigned owner, Message m) {
    object_request(owner, &m);
    return m;
}
static Message file(unsigned owner, unsigned mode) {
    return run(owner, (Message){.op = OpenDisk, .n = 2, .a = 3, .b = 7, .c = mode, .data = {'x'}});
}
static void close_ok(unsigned owner, u32 number) {
    Message m = run(owner, (Message){.op = CloseObject, .value = number});
    CHECK(m.value && !m.error && !lookup(owner, number));
}
static void table(void) {
    u32 allocated[OpenCount];
    for (unsigned i = 0; i < OpenCount; i++) {
        Message m = file(0, i ? 3 : 1);
        CHECK(!m.error && m.value == FirstFile + 4 * i);
        allocated[i] = m.value;
    }
    // No room: a truncating open cannot change the file or grant a handle.
    Message m = run(0, (Message){.op = WriteDisk, .value = allocated[0], .n = 1, .data = {23}});
    CHECK(m.value && file(0, 2).error == 4 && files[0].length == 1 && files[0].bytes[0] == 23);
    CHECK(run(0, (Message){.op = CopyHandle, .value = allocated[0]}).error == 4);
    close_ok(0, allocated[2]);
    CHECK(run(0, (Message){.op = AnonymousPipe}).error == 4 && !handle_tags[0][2]);
    close_ok(0, allocated[31]);
    m = run(0, (Message){.op = AnonymousPipe});
    CHECK(m.value && m.a == ReusedBase + 8 && m.b == ReusedBase + 124);
    CHECK(!lookup(0, allocated[2]) && !lookup(0, allocated[31]));
    CHECK(!lookup(0, m.a + 1) && !lookup(0, m.a + (1ul << 32)) && !lookup(1, m.a));
    CHECK(!lookup(0, ThreadToken) && !lookup(0, ReusedEnd) && !lookup(Clients, m.a));
    CHECK(lookup(0, m.a)->pipe == lookup(0, m.b)->pipe);
    close_ok(0, m.a);
    close_ok(0, m.b);
    // Keep a duplicate while the original slot is reused. One cursor
    // belongs to this pair, all independently opened positions start at 0.
    Message dup = run(0, (Message){.op = CopyHandle, .value = allocated[0]});
    CHECK(dup.value && dup.value != m.a && !lookup(0, m.a));
    FileCursor *saved = lookup(0, dup.value)->cursor;
    CHECK(saved->refs == 2 && saved->offset == 1);
    close_ok(0, allocated[0]);
    CHECK(saved->refs == 1);
    u32 previous = allocated[0];
    for (unsigned i = 0; i < 4096; i++) {
        CHECK(file(0, 1).error == 80 && !lookup(0, previous));
        m = file(0, 3);
        CHECK(!m.error && m.value != previous && !lookup(0, previous));
        CHECK(run(0, (Message){.op = CloseObject, .value = previous}).error == 6);
        Handle *h = lookup(0, m.value);
        CHECK(h && h->cursor != saved && !h->cursor->offset && !h->flags && !h->pipe);
        CHECK(saved->refs == 1 && saved->offset == 1);
        h->cursor->offset = 19;
        previous = m.value;
        close_ok(0, previous);
    }
    // A tag at its maximum retires the slot, without wrapping.
    handle_tags[0][0] = ReusedEnd - 2 * TagStep;
    m = file(0, 3);
    CHECK(m.value == ReusedEnd - TagStep);
    close_ok(0, m.value);
    CHECK(free_slot(0, OpenCount) == 31 && !lookup(0, m.value));
    release_all(0);
    CHECK(!saved->refs);
}
static void inherited(void) {
    // Reused slots for the directory, its duplicate and a child pair.
    // A child sees the inherited number even after the parent closes it.
    Message root = {.op = OpenDisk, .a = 1, .b = 7, .c = 3 | AcceptDirectory, .inherit = 1};
    u32 dir = run(0, root).value;
    Handle *h = lookup(0, dir);
    CHECK(h && dir >= ReusedBase && h->file->directory);
    FileCursor *first = h->cursor;
    first->scan.after.ch[0] = 'x';
    u32 second = run(0, (Message){.op = CopyHandle, .value = dir}).value;
    CHECK(lookup(0, second)->cursor == first && first->refs == 2);
    static const u16 image[] = u"Q";
    image_paths[1] = (GuestImage){.name = 0, .length = 1, .path = {'Q'}};
    child_mode = 1;
    Message start = {.op = Launch, .a = 2, .n = 8, .b = 4, .c = 1, .value = 4};
    memcpy(start.data, image, 2);
    start.data[2] = 'Q';
    CHECK(!process_request(0, &start) && start.a >= ReusedBase && start.b >= ReusedBase);
    CHECK(lookup(0, start.a)->completion == &child.process);
    CHECK(lookup(0, start.b)->completion == &child.primary);
    CHECK(lookup(1, dir) && lookup(1, dir)->cursor == first && !lookup(1, second) &&
          first->refs == 3);
    close_ok(0, dir);
    u32 next = run(0, root).value;
    CHECK(next != dir && !lookup(0, dir) && lookup(0, next)->cursor != first);
    CHECK(!lookup(0, next)->cursor->scan.after.ch[0] && first->scan.after.ch[0] == 'x');
    release_all(0);
    CHECK(first->refs == 1 && lookup(1, dir)->cursor == first);
    close_ok(1, dir);
    CHECK(!first->refs);
    for (unsigned i = 0; i < Clients * OpenCount; i++)
        CHECK(!positions[i].refs);
}
void boot(void) {
    static PipeStore store;
    pipe_store = &store;
    table();
    inherited();
    quit(0);
}
