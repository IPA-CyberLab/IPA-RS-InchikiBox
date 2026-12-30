#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 254);                                                              \
    } while (0)
static Message open_msg(u32 op) {
    return (Message){.op = op, .n = 2, .a = 2, .b = 0, .c = 2, .data = {'a', 0}};
}
#include "completion.h"
#include "waitcompletion.h"
#include "clipstore.h"
static void unicode_events(void) {
    static const u16 label[] = u"描画１回１";
    Message create = {.op = OpenEvent, .a = 1, .n = sizeof label - 2};
    memcpy(create.data, label, create.n);
    object_request(0, &create);
    CHECK(create.value && !create.error);
    SyncObject *first = lookup(0, create.value)->sync;
    Message copy = {.op = OpenEvent, .a = 1, .n = sizeof label - 2};
    memcpy(copy.data, label, copy.n);
    object_request(1, &copy);
    CHECK(copy.error == 183 && lookup(1, copy.value)->sync == first);
    Message other = {.op = OpenEvent, .a = 1, .n = sizeof label - 2};
    memcpy(other.data, label, other.n);
    encode(other.data + 4, 2, '1');
    object_request(1, &other);
    CHECK(!other.error && other.value && lookup(1, other.value)->sync != first);
    Name parsed;
    Message part = {.n = 4};
    encode(part.data, 2, 0xd83d);
    encode(part.data + 2, 2, 0xddd2);
    CHECK(parse_sync_name(&parsed, &part));
    const u16 invalid[][2] = {{'a', '\\'},      {'a', '/'},     {'A', 0},     {'a', 0xd800},
                              {0xd800, 0xd800}, {0xdc00, 0x30}, {0xd800, 'a'}};
    for (unsigned i = 0; i < sizeof invalid / sizeof *invalid; i++) {
        part = (Message){.op = OpenEvent, .n = 4};
        memcpy(part.data, invalid[i], 4);
        object_request(0, &part);
        CHECK(!part.value && part.error == 123);
    }
    release_all(0);
    release_all(1);
}
static void metadata_access(void) {
    Message bad = open_msg(OpenDisk);
    unsigned initial = file_count;
    bad.data[0] = 'z';
    bad.a = 0x80000000u;
    object_request(0, &bad);
    CHECK(bad.error == 87 && file_count == initial);
    Message file = open_msg(OpenDisk);
    file.data[0] = 'z';
    file.a = WriteMetadata;
    file.b = 7;
    file.c = 1;
    object_request(0, &file);
    Handle *opened = lookup(0, file.value);
    CHECK(opened && opened->granted == WriteMetadata && !opened->rights);
    Message m = {.op = CopyHandle, .value = file.value};
    object_request(0, &m);
    u64 handle = m.value;
    CHECK(lookup(0, handle) && lookup(0, handle)->granted == WriteMetadata);
    m = (Message){.op = FileDetails, .value = handle, .a = 1};
    object_request(0, &m);
    CHECK(!m.value && !m.n && m.error == 5);
    m = (Message){.op = FileDetails, .value = handle};
    object_request(1, &m);
    CHECK(!m.value && !m.n && m.error == 6);
    m = (Message){.op = ChangeDetails, .value = handle, .n = 40};
    encode(m.data + 32, 4, 2);
    object_request(0, &m);
    CHECK(m.value && file_flags(opened->file) == 2);
    m = (Message){.op = WriteDisk, .value = handle, .n = 1};
    object_request(0, &m);
    CHECK(!m.value && !m.n && m.error == 5 && !opened->file->length);
    m = (Message){.op = MarkDeletion, .value = handle, .a = 1};
    object_request(0, &m);
    CHECK(!m.value && m.error == 5 && !opened->file->pending);
    release_all(0);
    m = (Message){.op = DeleteDisk, .n = 2, .data = {'z'}};
    object_request(0, &m);
    CHECK(m.value && file_count == initial);
}
static void disk_notifications(void) {
    unsigned initial = file_count;
    Message file = open_msg(OpenDisk);
    file.data[0] = 'q';
    file.c = OverlappedOpen | 1;
    file.a = CanWait | 3;
    object_request(0, &file);
    Handle *h = lookup(0, file.value);
    CHECK(h && h->cursor->overlapped && h->cursor->completed);
    Message copy = {.op = CopyHandle, .value = file.value};
    object_request(0, &copy);
    CHECK(lookup(0, copy.value)->cursor == h->cursor);
    Message poll = {.op = BeginWait, .n = 4};
    encode(poll.data, 4, copy.value);
    Message wait = poll;
    object_request(0, &wait);
    CHECK(!wait.value && !wait.error);
    Message normal = {.op = WriteDisk, .value = copy.value, .n = 1, .data = {'1'}};
    object_request(0, &normal);
    CHECK(normal.error == 87 && !normal.n && !normal.value && !h->file->length);
    Message other = {.op = OpenEvent};
    object_request(1, &other);
    SyncObject *peer = lookup(1, other.value)->sync;
    CHECK(!peer->signaled);
    Message denied = {.op = OpenEvent, .value = SyncAccess | CanWait};
    object_request(0, &denied);
    Message dst = {.op = OpenEvent};
    object_request(0, &dst);
    SyncObject *event = lookup(0, dst.value)->sync;
    CHECK(!event->signaled);
    Message put = {.op = WriteAtDisk,
                   .value = copy.value,
                   .c = 1,
                   .a = 3,
                   .n = 1,
                   .data = {'Q'},
                   .completion_event = dst.value};
    Message m = put;
    m.completion_event = file.value;
    object_request(0, &m);
    CHECK(m.error == 6 && !m.value && !m.n && !h->file->length);
    m = put;
    m.completion_event = denied.value;
    object_request(0, &m);
    CHECK(m.error == 5 && !m.value && !m.n && !h->file->length);
    m = put;
    m.completion_event = other.value;
    CHECK(!lookup(0, other.value) || !lookup(0, other.value)->sync);
    object_request(0, &m);
    CHECK(m.error == 6 && !m.value && !m.n && !h->file->length && !peer->signaled);
    m = put;
    m.a = VolumeBytes;
    object_request(0, &m);
    CHECK(!m.value && m.error == 112 && !event->signaled && h->cursor->completed);
    object_request(0, &put);
    CHECK(put.value && put.n == 1 && h->file->length == 4 && h->file->bytes[3] == 'Q');
    CHECK(!h->cursor->offset && !h->cursor->completed && event->signaled && !peer->signaled);
    wait = poll;
    object_request(0, &wait);
    CHECK(wait.value == WaitTimedOut);
    m = (Message){.op = ReadAtDisk, .value = file.value, .c = 1, .a = 3, .n = 1};
    object_request(0, &m);
    CHECK(m.value && m.n == 1 && m.data[0] == 'Q' && h->cursor->completed);
    for (unsigned i = 0; i < 2; i++) {
        wait = poll;
        object_request(0, &wait);
        CHECK(!wait.value && !wait.error);
    }
    release_all(0);
    release_all(1);
    m = (Message){.op = DeleteDisk, .n = 2, .data = {'q'}};
    object_request(0, &m);
    CHECK(m.value && file_count == initial);
}
#include "byteranges.h"
static void pulses(void) {
    Message first = {.op = OpenEvent, .a = 1}, second = {.op = OpenSemaphore, .b = 2};
    object_request(0, &first);
    object_request(0, &second);
    CHECK(first.value && second.value);
    // Wait-all cannot keep an earlier pulse for when the other condition
    // becomes true, or take the semaphore twice on consecutive pulses.
    Message both = {.op = BeginWait, .b = 1, .c = RetainSet, .n = 8};
    encode(both.data, 4, first.value);
    encode(both.data + 4, 4, second.value);
    object_request(0, &both);
    CHECK(both.value == WaitTimedOut);
    SyncObject *gate = lookup(0, first.value)->sync;
    SyncObject *count = lookup(0, second.value)->sync;
    pulse_event(gate);
    CHECK(!gate->signaled && try_set(0, 0, &both.error) == WaitTimedOut);
    Message post = {.op = PostSemaphore, .a = 2, .value = second.value};
    object_request(0, &post);
    CHECK(post.value && count->signaled == 2 && try_set(0, 0, &both.error) == WaitTimedOut);
    pulse_event(gate);
    pulse_event(gate);
    CHECK(!gate->signaled && count->signaled == 1 && !try_set(0, 0, &both.error));
    Message cancel = {.op = CancelObjectWait};
    object_request(0, &cancel);
    CHECK(!cancel.error && cancel.b == 1);
    // A fresh wait in the same slot starts with no committed result.
    both = (Message){.op = BeginWait, .c = RetainSet, .n = 8};
    encode(both.data, 4, second.value);
    encode(both.data + 4, 4, first.value);
    object_request(0, &both);
    CHECK(!both.value && !count->signaled);
    both = (Message){.op = BeginWait, .c = RetainSet, .n = 8};
    encode(both.data, 4, second.value);
    encode(both.data + 4, 4, first.value);
    object_request(0, &both);
    CHECK(both.value == WaitTimedOut && try_set(0, 0, &both.error) == WaitTimedOut);
    pulse_event(gate);
    CHECK(!gate->signaled && try_set(0, 0, &both.error) == 1);
    cancel = (Message){.op = CancelObjectWait};
    object_request(0, &cancel);
    CHECK(!cancel.error && cancel.b == 2);
    release_all(0);
}
#include "linksave/unit.h"
void boot(void) {
    u8 buf[] = {1, 2, 3, 4, 5};
    memmove(buf + 1, buf, 4);
    CHECK(buf[0] == 1 && buf[1] == 1 && buf[4] == 4);
    memmove(buf, buf + 1, 4);
    CHECK(buf[0] == 1 && buf[2] == 3 && buf[3] == 4);
    Message file = open_msg(OpenDisk);
    object_open(0, &file);
    CHECK(file.value == FirstFile && !lookup(1, file.value));
    Message data = {.op = WriteDisk, .n = 4, .data = {1, 2, 3, 4}};
    disk_io(0, lookup(0, file.value), &data);
    CHECK(data.value && data.n == 4);
    Message contender = open_msg(OpenDisk);
    object_open(1, &contender);
    CHECK(contender.value == ~0ul && contender.error == 32);
    CHECK(file_count == 1 && files[0].length == 4 && files[0].bytes[3] == 4);
    release_all(0);
    CHECK(!lookup(0, file.value));
    contender = open_msg(OpenDisk);
    object_open(1, &contender);
    CHECK(contender.value == FirstFile && contender.error == 183 && !files[0].length);
    Message event = open_msg(OpenEvent);
    event.a = 0;
    object_open(0, &event);
    Message existing = open_msg(OpenEvent);
    existing.b = 1;
    object_open(1, &existing);
    CHECK(existing.error == 183);
    SyncObject *e = lookup(0, event.value)->sync;
    CHECK(e == lookup(1, existing.value)->sync && !e->manual && !e->signaled && e->refs == 2);
    Message wait = {.op = BeginWait, .n = 4, .a = 1, .c = RetainSet};
    encode(wait.data, 4, event.value);
    object_request(0, &wait);
    CHECK(wait.value == WaitTimedOut);
    Message signal = {.op = Signal, .value = existing.value};
    object_request(1, &signal);
    Message cancel = {.op = CancelObjectWait, .a = 1};
    object_request(1, &cancel);
    CHECK(cancel.value == WaitFailed && cancel.error == 87 && wait_sets[0][1].n == 1);
    cancel = (Message){.op = CancelObjectWait, .a = ThreadLimit};
    object_request(0, &cancel);
    CHECK(cancel.value == WaitFailed && wait_sets[0][1].n == 1);
    cancel = (Message){.op = CancelObjectWait, .a = 1, .n = 4};
    object_request(0, &cancel);
    CHECK(cancel.value == WaitFailed && wait_sets[0][1].n == 1);
    cancel = (Message){.op = CancelObjectWait, .a = 1};
    object_request(0, &cancel);
    CHECK(!cancel.value && !wait_sets[0][1].n && e->signaled);
    // MsgWaitForMultipleObjects(Ex) with wait-all and no matching
    // input validates the array but must leave auto-reset events alone.
    Message probe = {.op = BeginWait, .n = 4, .a = 1, .b = 1, .c = ValidateSet};
    encode(probe.data, 4, event.value);
    object_request(0, &probe);
    CHECK(probe.value == WaitTimedOut && !probe.error && !wait_sets[0][1].n && e->signaled);
    probe = (Message){.op = BeginWait, .n = 8, .a = 1, .b = 1, .c = ValidateSet};
    encode(probe.data, 4, event.value);
    object_request(0, &probe);
    CHECK(probe.value == WaitFailed && probe.error == 6 && !wait_sets[0][1].n && e->signaled);
    probe = (Message){.op = BeginWait, .n = 4, .a = 1, .b = 1, .c = ValidateSet | RetainSet};
    encode(probe.data, 4, event.value);
    object_request(0, &probe);
    CHECK(probe.value == WaitFailed && probe.error == 87 && !wait_sets[0][1].n && e->signaled);
    Message interrupt = {.op = BeginWait, .n = 4, .a = 1, .c = InterruptSet};
    encode(interrupt.data, 4, event.value);
    object_request(0, &interrupt);
    CHECK(interrupt.value == WaitIoCompletion && !wait_sets[0][1].n && e->signaled);
    interrupt = (Message){.op = BeginWait, .n = 8, .a = 1, .c = InterruptSet};
    encode(interrupt.data, 4, event.value);
    encode(interrupt.data + 4, 4, 0);
    object_request(0, &interrupt);
    CHECK(interrupt.value == WaitFailed && interrupt.error == 6 && !wait_sets[0][1].n &&
          e->signaled);
    CHECK(try_set(0, 1, &wait.error) == WaitFailed && wait.error == 87);
    wait = (Message){.op = BeginWait, .n = 4, .a = 1, .c = RetainSet};
    encode(wait.data, 4, event.value);
    object_request(0, &wait);
    CHECK(!wait.value && !e->signaled);
    wait = (Message){.op = BeginWait, .n = 4, .a = 1, .c = RetainSet};
    encode(wait.data, 4, event.value);
    object_request(0, &wait);
    CHECK(wait.value == WaitTimedOut && wait_sets[0][1].n == 1);
    object_request(1, &(Message){.op = Signal, .value = existing.value});
    CHECK(!try_set(0, 1, &wait.error));
    CHECK(try_set(0, 1, &wait.error) == WaitTimedOut);
    release_all(0);
    CHECK(!wait_sets[0][1].n && e->refs == 1);
    release_all(1);
    CHECK(e->refs == 0);
    Message wide = open_msg(OpenDisk);
    wide.a = wide.b = 3;
    object_open(1, &wide);
    Handle *opened = lookup(1, wide.value);
    CHECK(opened);
    Message second = open_msg(OpenDisk);
    second.a = second.b = 3;
    second.c = 3;
    second.inherit = 2;
    object_open(1, &second);
    CHECK(second.value == ~0ul && second.error == 87);
    second = (Message){.op = OpenDisk, .n = 2, .data = {'a'}, .a = 3, .b = 3, .c = 3, .inherit = 1};
    object_open(1, &second);
    Handle *independent = lookup(1, second.value);
    CHECK(independent && independent->flags == 1 && independent->file == opened->file &&
          independent->cursor != opened->cursor);
    Message alias = {.op = CopyHandle, .value = wide.value};
    object_request(1, &alias);
    Handle *copy = lookup(1, alias.value);
    CHECK(copy && copy != opened && copy->cursor == opened->cursor);
    Message seek = {.op = SeekDisk, .a = 7, .b = 1};
    disk_position(opened, &seek);
    CHECK(seek.value && seek.a == 7 && seek.b == 1 && opened->cursor->offset == 0x100000007ul);
    release(opened);
    opened = copy;
    CHECK(!independent->cursor->offset && copy->cursor->offset == 0x100000007ul);
    Message beyond = {.op = ReadDisk, .n = 1};
    disk_io(0, opened, &beyond);
    CHECK(beyond.value && !beyond.n);
    beyond = (Message){.op = WriteDisk, .n = 1};
    disk_io(0, opened, &beyond);
    CHECK(!beyond.value && beyond.error == 112 && !opened->file->length);
    Message end = {.op = EndDisk};
    disk_position(opened, &end);
    CHECK(!end.value && end.error == 112 && !opened->file->length);
    Message at = {.op = WriteAtDisk, .value = alias.value, .a = 2, .c = 1, .n = 1, .data = {81}};
    object_request(1, &at);
    CHECK(at.value && at.n == 1 && copy->cursor->offset == 3 && !independent->cursor->offset);
    at = (Message){.op = WriteAtDisk, .value = second.value, .c = 2, .n = 1, .data = {82}};
    object_request(1, &at);
    CHECK(at.value && copy->cursor->offset == 3 && independent->cursor->offset == 4);
    at = (Message){.op = ReadAtDisk, .value = alias.value, .c = 1, .n = 8};
    object_request(1, &at);
    CHECK(at.value && at.n == 4 && copy->cursor->offset == 4 && decode(at.data, 4) == 0x52510000);
    for (unsigned i = 0; i < 3; i++) {
        at = (Message){.op = ReadAtDisk, .value = alias.value, .b = ~0u, .c = i + 1, .n = 3};
        object_request(1, &at);
        CHECK(!at.value && at.error == 87 && !at.n && copy->cursor->offset == 4);
    }
    at = (Message){.op = WriteAtDisk, .value = alias.value, .a = VolumeBytes, .c = 1, .n = 1};
    object_request(1, &at);
    CHECK(!at.value && at.error == 112 && copy->cursor->offset == 4 && opened->file->length == 4);
    at = (Message){.op = ResizeDisk, .value = alias.value, .a = 1};
    object_request(1, &at);
    CHECK(at.value && opened->file->length == 1 && copy->cursor->offset == 4);
    at = (Message){.op = ResizeDisk, .value = alias.value, .a = 4};
    object_request(1, &at);
    CHECK(at.value && !decode(opened->file->bytes, 4) && independent->cursor->offset == 4);
    Message pending = open_msg(OpenDisk);
    pending.data[0] = 'b';
    pending.b = 7;
    object_open(0, &pending);
    Message other = open_msg(OpenDisk);
    other.data[0] = 'B';
    other.a = 1;
    other.b = 7;
    other.c = 3;
    object_open(1, &other);
    CHECK(lookup(0, pending.value)->file == lookup(1, other.value)->file);
    Message stable = open_msg(OpenDisk);
    stable.data[0] = 'c';
    object_open(1, &stable);
    Handle *kept = lookup(1, stable.value);
    CHECK(kept && file_count == 3);
    Message remove = {.op = DeleteDisk, .n = 2, .data = {'b'}};
    object_request(0, &remove);
    CHECK(remove.value);
    release(lookup(0, pending.value));
    CHECK(file_count == 3 && lookup(1, other.value)->file->pending);
    release(lookup(1, other.value));
    CHECK(file_count == 2 && kept->file == files + 1 && kept->file->name.ch[0] == 'c');
    release_all(1);
    Message malformed = {.op = MoveDisk, .n = 4, .a = 0xffffffffu, .data = {'c', 0, 'd'}};
    object_request(0, &malformed);
    CHECK(!malformed.value && malformed.error == 123);
    CHECK(file_count == 2 && files[1].name.ch[0] == 'c');
    Message bad = open_msg(OpenDisk);
    bad.data[0] = '/';
    object_open(0, &bad);
    CHECK(bad.error == 123);
    Message c = {.op = ClipRead, .b = UnicodeText, .n = FileBytes};
    CHECK(clip_request(0, &c) == ClipboardNotOpen);
    c.op = ClipOpen;
    CHECK(!clip_request(0, &c) && clip_request(1, &c) == 5);
    c.op = ClipEmpty;
    CHECK(!clip_request(0, &c));
    c = (Message){.op = ClipPut, .b = UnicodeText, .n = 4, .data = {0xe5, 0x65}};
    CHECK(clip_request(0, &c) == 5); // NULL opener does not become the owner
    c.op = ClipClose;
    CHECK(!clip_request(0, &c));
    c.op = ClipOpen;
    c.a = 1;
    c.b = 0x10001;
    CHECK(!clip_request(0, &c));
    c.op = ClipEmpty;
    CHECK(!clip_request(0, &c));
    c.op = ClipPut;
    c.b = UnicodeText;
    c.n = 2;
    CHECK(clip_request(0, &c) == 87); // no terminator
    c.n = 4;
    CHECK(!clip_request(0, &c));
    release_all(0);
    c = (Message){.op = ClipOpen, .a = 1, .b = 0x10002};
    CHECK(!clip_request(1, &c));
    c = (Message){.op = ClipRead, .b = UnicodeText, .n = FileBytes};
    CHECK(!clip_request(1, &c) && c.n == 4 && c.data[0] == 0xe5 && c.data[1] == 0x65);
    c.op = ClipEmpty;
    CHECK(!clip_request(1, &c) && !clip.count && !clip.stored);
    clip_release(1);
    clipboard_storage();
    // Explicit zero rights must survive duplication, even though default
    // rights are granted to a Win32 CreateEventW caller.
    Message create = {.op = OpenEvent, .value = SyncAccess | 4};
    object_request(0, &create);
    CHECK(!create.value && create.error == 87);
    create = (Message){.op = OpenEvent, .value = SyncAccess, .b = 1};
    object_request(0, &create);
    CHECK(create.value && !lookup(0, create.value)->rights);
    Message dup = {.op = CopyHandle, .value = create.value};
    object_request(0, &dup);
    CHECK(dup.value && !lookup(0, dup.value)->rights);
    Message change = {.op = Reset, .value = dup.value};
    object_request(0, &change);
    CHECK(!change.value && change.error == 5);
    wait = (Message){.op = BeginWait, .n = 4};
    encode(wait.data, 4, dup.value);
    object_request(0, &wait);
    CHECK(wait.value == WaitFailed && wait.error == 5);
    CHECK(lookup(0, create.value)->sync->signaled == 1);
    Message src = {.op = OpenEvent};
    object_request(0, &src);
    Handle *sender = lookup(0, src.value);
    CHECK(sender && !sender->sync->signaled);
    Message both = {.op = SignalWait, .n = 4, .value = src.value};
    encode(both.data, 4, create.value);
    object_request(0, &both);
    CHECK(both.value == WaitFailed && both.error == 5 && !sender->sync->signaled);
    both = (Message){.op = SignalWait, .n = 8, .value = src.value};
    object_request(0, &both);
    CHECK(both.value == WaitFailed && both.error == 87 && !sender->sync->signaled);
    Message dst = {.op = OpenEvent};
    object_request(0, &dst);
    both = (Message){.op = SignalWait, .n = 4, .value = src.value, .a = 1, .c = 1};
    encode(both.data, 4, dst.value);
    object_request(0, &both);
    CHECK(both.value == WaitTimedOut && sender->sync->signaled && wait_sets[0][1].n == 1);
    signal = (Message){.op = Signal, .value = dst.value};
    object_request(0, &signal);
    CHECK(signal.value && !try_set(0, 1, &both.error) && !lookup(0, dst.value)->sync->signaled);
    release_all(0);
    unicode_events();
    metadata_access();
    disk_notifications();
    static PipeStore io;
    pipe_store = &io;
    port_tests();
    test_wait_packets();
    byte_range_checks();
    pending_lock_checks();
    lock_port_checks();
    pulses();
    inline_files();
    quit(0);
}
