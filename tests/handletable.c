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
    CHECK(!pipe_store->anonymous[0].slots);
    close_ok(0, allocated[31]);
    m = run(0, (Message){.op = AnonymousPipe});
    CHECK(m.value && m.a == ReusedBase + 8 && m.b == ReusedBase + 124);
    CHECK(!lookup(0, allocated[2]) && !lookup(0, allocated[31]));
    CHECK(!lookup(0, m.a + 1) && !lookup(0, m.a + (1ul << 32)) && !lookup(1, m.a));
    CHECK(!lookup(0, ThreadToken) && !lookup(0, ReusedEnd) && !lookup(Clients, m.a));
    CHECK(lookup(0, m.a)->pipe == lookup(0, m.b)->pipe);
    close_ok(0, m.a);
    close_ok(0, m.b);
    CHECK(pipe_store->anonymous[0].slots && !pipe_store->anonymous[1].slots);
    // Keep a duplicate while the original slot is reused. One cursor
    // belongs to this pair, all independently opened positions start at 0.
    Message dup = run(0, (Message){.op = CopyHandle, .value = allocated[0]});
    CHECK(dup.value && dup.value != m.a && !lookup(0, m.a));
    FileCursor *saved = lookup(0, dup.value)->cursor;
    CHECK(saved->refs == 2 && saved->offset == 1);
    close_ok(0, allocated[0]);
    CHECK(saved->refs == 1);
    // A reply flag cannot be supplied by the worker. An invalid request
    // neither seeks nor initializes another open's data transfer state.
    FileCursor *other = lookup(0, allocated[1])->cursor;
    Message probe = {.op = ReadAtDisk, .value = allocated[1], .n = 1, .a = 9};
    probe.c = DiskCached | 1;
    CHECK(run(0, probe).error == 87 && !other->cached_io && !other->offset);
    probe.c = 1;
    CHECK(!run(0, probe).n && !other->cached_io && other->offset == 9);
    probe.a = 0;
    m = run(0, probe);
    CHECK(m.value && m.n == 1 && m.data[0] == 23 && m.c != DiskCached && other->cached_io);
    probe.a = 9;
    m = run(0, probe);
    CHECK(m.value && !m.n && m.c == DiskCached && other->offset == 1);
    probe.value = dup.value;
    probe.a = 0;
    m = run(0, probe);
    CHECK(m.value && m.n == 1 && m.data[0] == 23 && m.c == DiskCached);
    u32 previous = allocated[0];
    for (unsigned i = 0; i < 4096; i++) {
        CHECK(file(0, 1).error == 80 && !lookup(0, previous));
        m = file(0, 3);
        CHECK(!m.error && m.value != previous && !lookup(0, previous));
        CHECK(run(0, (Message){.op = CloseObject, .value = previous}).error == 6);
        Handle *h = lookup(0, m.value);
        CHECK(h && h->cursor != saved && !h->cursor->offset && !h->flags && !h->pipe);
        CHECK(saved->refs == 1 && saved->offset == 1);
        CHECK(!h->cursor->cached_io);
        h->cursor->cached_io = 1;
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
    clients = 2;
    image_paths[1] = (GuestImage){.name = 0, .length = 1, .path = {'Q'}};
    child_mode = 1;
    Message start = {.op = Launch, .a = 2, .n = 8, .b = 4, .c = 1, .value = 4};
    memcpy(start.data, image, 2);
    start.data[2] = 'Q';
    CHECK(!process_request(0, &start) && start.a >= ReusedBase && start.b >= ReusedBase);
    CHECK(lookup(0, start.a)->completion == &launched[1].process);
    CHECK(lookup(0, start.b)->completion == &launched[1].primary);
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
static void restricted(void) {
    const u32 kinds[] = {OpenEvent, OpenSemaphore, OpenMutex};
    for (unsigned i = 0; i < 3; i++) {
        u32 kind = kinds[i];
        u32 h = run(0, (Message){.op = kind, .b = kind == OpenSemaphore ? 1 : 0}).value;
        CHECK(h && lookup(0, h) && lookup(0, h)->sync);
        SyncObject *o = lookup(0, h)->sync;
        Message copy = {.op = CopyHandle, .value = h, .c = CopyRights, .b = CanWait};
        u32 limited = run(0, copy).value;
        CHECK(limited && o->refs == 2 && !wait_access(lookup(0, limited)));
        if (kind != OpenMutex) {
            Message signal = {
                .op = kind == OpenEvent ? Signal : PostSemaphore, .a = 1, .value = limited};
            CHECK(run(0, signal).error == 5 && !o->signaled);
            signal.value = h;
            CHECK(run(0, signal).value && o->signaled);
        }
        copy.value = limited;
        copy.b = kind == OpenMutex ? 1 : CanChange;
        CHECK(run(0, copy).error == 5 && o->refs == 2);
        copy.b = 0;
        u32 empty = run(0, copy).value;
        CHECK(empty && wait_access(lookup(0, empty)) == 5 && o->refs == 3);
        copy.c = 4;
        CHECK(run(0, copy).error == 50 && o->refs == 3);
        copy.value = h;
        copy.c = CopyAndClose | CopyRights;
        copy.b = CanWait;
        u32 transferred = run(0, copy).value;
        CHECK(transferred && transferred != h && !lookup(0, h) && o->refs == 3);
        CHECK(lookup(0, transferred)->rights == CanWait && run(0, copy).error == 6);
        copy.value = empty;
        CHECK(run(0, copy).error == 5 && !lookup(0, empty) && o->refs == 2);
        close_ok(0, transferred);
        CHECK(o->refs == 1);
        close_ok(0, limited);
        CHECK(!o->refs);
    }
}
static void full_transfer(void) {
    u32 h = run(0, (Message){.op = OpenEvent}).value;
    SyncObject *o = lookup(0, h)->sync;
    // table() permanently retired slot zero with a final generation tag.
    CHECK(!can_reuse(handle_tags[0][0], ReusedBase));
    unsigned limit = OpenCount - 1;
    for (unsigned i = 1; i < limit; i++)
        CHECK(run(0, (Message){.op = CopyHandle, .value = h}).value);
    CHECK(o->refs == limit);
    Message x = {.op = CopyHandle, .value = h, .c = CopyAndClose};
    CHECK(run(0, x).error == 4 && o->refs == limit - 1 && !lookup(0, h));
    u32 other = run(0, (Message){.op = OpenEvent}).value;
    CHECK(other && other != h && run(0, x).error == 6 && lookup(0, other));
    release_all(0);
    CHECK(!o->refs);
}
// Exercise broker validation independent of the worker's API decoder.
static void atom_checks(void) {
    Message m = {.op = SessionAtom, .value = 42, .a = AtomAdd, .n = 1};
    CHECK(atom_operation(&m) == 87 && !m.n && !m.value);
    m.n = AtomBytes + 2;
    CHECK(atom_operation(&m) == 87 && !m.n && !m.value);
    m.n = 4;
    m.data[0] = 'A';
    CHECK(atom_operation(&m) == 87 && !m.n && !m.value); // embedded NUL
    m.n = 2;
    m.b = 5;
    CHECK(atom_operation(&m) == 87 && !m.n && !m.value);
    m.b = 0;
    m.n = 2;
    CHECK(!atom_operation(&m) && m.value == AtomFirst);
    m.a = AtomRead;
    m.b = AtomFirst + AtomSlots;
    CHECK(atom_operation(&m) == 6 && !m.n && !m.value);
    m.b = AtomFirst;
    m.n = 2;
    CHECK(atom_operation(&m) == 87 && !m.n && !m.value);
    CHECK(!atom_operation(&m) && m.n == 2 && decode(m.data, 2) == 'A');
    m.a = AtomAdd;
    m.b = 0;
    strings_by_atom[0].references = ~0u;
    CHECK(atom_operation(&m) == 8 && !m.value && !m.n);
    CHECK(strings_by_atom[0].references == ~0u);
    strings_by_atom[0].references = 1;
    m.a = AtomErase;
    m.b = AtomFirst;
    CHECK(!atom_operation(&m) && !m.n && !strings_by_atom[0].spelling[0]);
    CHECK(atom_operation(&m) == 6 && !m.value && !m.n);
    m.a = AtomRead;
    m.b = AtomFirst - 1;
    CHECK(!atom_operation(&m) && m.n == 12 && decode(m.data, 2) == '#');
    m.a = AtomFind;
    m.b = 0;
    CHECK(!atom_operation(&m) && m.value == AtomFirst - 1);
    m.a = AtomAdd;
    m.b = ~0u;
    CHECK(atom_operation(&m) == 87 && !m.n && !m.value);
}
void boot(void) {
    atom_checks();
    static PipeStore store;
    pipe_store = &store;
    table();
    inherited();
    restricted();
    full_transfer();
    quit(0);
}
