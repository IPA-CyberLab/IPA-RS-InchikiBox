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
    Event *e = lookup(0, event.value)->event;
    CHECK(e == lookup(1, existing.value)->event && !e->manual && !e->signaled && e->refs == 2);
    Message wait = {.op = Wait, .value = event.value, .a = 12};
    CHECK(!object_request(0, &wait, 3000) && deadline[0] == 12003000);
    Message signal = {.op = Signal, .value = existing.value};
    CHECK(object_request(1, &signal, 0) && consume(waiting[0]) && !consume(e));
    release_all(0);
    CHECK(!waiting[0] && e->refs == 1);
    release_all(1);
    CHECK(e->refs == 0);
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
    quit(0);
}
