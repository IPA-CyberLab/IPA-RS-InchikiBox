#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static Message open_msg(u32 op) {
    return (Message){.op = op, .n = 2, .a = 2, .b = 0, .c = 2, .data = {'a', 0}};
}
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
    disk_io(lookup(0, file.value), &data);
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
    Message wait = {.op = BeginWait, .n = 4, .a = 1, .c = 12};
    encode(wait.data, 4, event.value);
    object_request(0, &wait);
    CHECK(wait.value == WaitTimedOut);
    Message signal = {.op = Signal, .value = existing.value};
    object_request(1, &signal);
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
    CHECK(seek.value && seek.a == 7 && seek.b == 1 && *opened->cursor == 0x100000007ul);
    release(opened);
    opened = copy;
    CHECK(!*independent->cursor && *copy->cursor == 0x100000007ul);
    Message beyond = {.op = ReadDisk, .n = 1};
    disk_io(opened, &beyond);
    CHECK(beyond.value && !beyond.n);
    beyond = (Message){.op = WriteDisk, .n = 1};
    disk_io(opened, &beyond);
    CHECK(!beyond.value && beyond.error == 112 && !opened->file->length);
    Message end = {.op = EndDisk};
    disk_position(opened, &end);
    CHECK(!end.value && end.error == 112 && !opened->file->length);
    Message at = {.op = WriteAtDisk, .value = alias.value, .a = 2, .c = 1, .n = 1, .data = {81}};
    object_request(1, &at);
    CHECK(at.value && at.n == 1 && *copy->cursor == 3 && !*independent->cursor);
    at = (Message){.op = WriteAtDisk, .value = second.value, .c = 2, .n = 1, .data = {82}};
    object_request(1, &at);
    CHECK(at.value && *copy->cursor == 3 && *independent->cursor == 4);
    at = (Message){.op = ReadAtDisk, .value = alias.value, .c = 1, .n = 8};
    object_request(1, &at);
    CHECK(at.value && at.n == 4 && *copy->cursor == 4 && decode(at.data, 4) == 0x52510000);
    for (unsigned i = 0; i < 3; i++) {
        at = (Message){.op = ReadAtDisk, .value = alias.value, .b = ~0u, .c = i + 1, .n = 3};
        object_request(1, &at);
        CHECK(!at.value && at.error == 87 && !at.n && *copy->cursor == 4);
    }
    at = (Message){.op = WriteAtDisk, .value = alias.value, .a = FileBytes, .c = 1, .n = 1};
    object_request(1, &at);
    CHECK(!at.value && at.error == 112 && *copy->cursor == 4 && opened->file->length == 4);
    at = (Message){.op = ResizeDisk, .value = alias.value, .a = 1};
    object_request(1, &at);
    CHECK(at.value && opened->file->length == 1 && *copy->cursor == 4);
    at = (Message){.op = ResizeDisk, .value = alias.value, .a = 4};
    object_request(1, &at);
    CHECK(at.value && !decode(opened->file->bytes, 4) && *independent->cursor == 4);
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
    Message c = {.op = ClipRead, .n = FileBytes};
    CHECK(clip_request(0, &c) == ClipboardNotOpen);
    c.op = ClipOpen;
    CHECK(!clip_request(0, &c) && clip_request(1, &c) == 5);
    c.op = ClipEmpty;
    CHECK(!clip_request(0, &c));
    c = (Message){.op = ClipPut, .n = 4, .data = {0xe5, 0x65}};
    CHECK(clip_request(0, &c) == 5); // NULL opener does not become the owner
    c.op = ClipClose;
    CHECK(!clip_request(0, &c));
    c.op = ClipOpen;
    c.a = 1;
    CHECK(!clip_request(0, &c));
    c.op = ClipEmpty;
    CHECK(!clip_request(0, &c));
    c.op = ClipPut;
    c.n = 2;
    CHECK(clip_request(0, &c) == 87); // no terminator
    c.n = 4;
    CHECK(!clip_request(0, &c));
    release_all(0);
    c.op = ClipOpen;
    CHECK(!clip_request(1, &c));
    c = (Message){.op = ClipRead, .n = FileBytes};
    CHECK(!clip_request(1, &c) && c.n == 4 && c.data[0] == 0xe5 && c.data[1] == 0x65);
    c.op = ClipEmpty;
    CHECK(!clip_request(1, &c) && !clip.length);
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
    quit(0);
}
