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
void boot(void) {
    CHECK(input_size(0) == 2 && input_size(129) == 4);
    CHECK(!valid_record((u8[]){2, 'X'}) && !valid_record((u8[]){1, 0}));
    CHECK(!valid_record((u8[]){130, 1, 0, 0}) && !valid_record((u8[]){129, 7, 0, 0}));
    CHECK(!valid_record((u8[]){128, 1, 160, 1}) && !valid_record((u8[]){129, 1, 0, 96}));
    CHECK(valid_record((u8[]){192, 0, 0xe5, 0x65}) && valid_record((u8[]){193, 0, 'A', 0}));
    CHECK(!valid_record((u8[]){194, 0, 0xe5, 0x65}) && !valid_record((u8[]){193, 1, 0xe5, 0x65}));
    CHECK(!valid_record((u8[]){192, 0, 0, 0xd8}) && !valid_record((u8[]){193, 0, 0xff, 0xdf}));
    CHECK(!valid_record((u8[]){192, 0, 27, 0}) && !valid_record((u8[]){193, 0, 0xff, 0xff}));
    Message m = {.a = 1};
    pointer_request(1, &m);
    CHECK(m.error == 50 && !capture_owner);
    desktop = 1;
    m = (Message){.a = 1};
    pointer_request(1, &m);
    CHECK(!m.value && !m.error && capture_owner == 2);
    pointer_request(1, &m);
    CHECK(m.value && !m.error);
    pointer_request(0, &m);
    CHECK(!m.value && m.error == 5 && capture_owner == 2);
    m = (Message){.a = 2};
    pointer_request(0, &m);
    CHECK(!m.value && capture_owner == 2);
    key_head[1] = QueueLength - 2;
    queue_input((u8[]){128, LeftDown, 9, 0}, 1);
    queue_input((u8[]){129, MovePointer, 0, 1}, 2);
    queue_input((u8[]){128, MovePointer, 0, 7}, 3);
    queue_input((u8[]){128, RightDown, 2, 2}, 4);
    queue_input((u8[]){128, RightUp, 4, 1}, 5);
    queue_input((u8[]){128, LeftUp, 7, 2}, 6);
    queue_input((u8[]){128, RightDown, 2, 0}, 7);
    queue_input((u8[]){129, CancelPointer, 0, 0}, 8);
    CHECK(key_count[1] == 7 && !key_count[0] && !buttons);
    InputEvent *e = inputs[1];
    CHECK(e[QueueLength - 2].message == 0x201 && e[QueueLength - 2].wp == 1);
    CHECK(e[QueueLength - 1].position == 7 << 16 && e[QueueLength - 1].time == 3);
    CHECK(e[0].message == 0x204 && e[0].wp == 3 && e[1].message == 0x205 && e[1].wp == 1);
    CHECK(e[2].message == 0x202 && !e[2].wp && e[3].wp == 2);
    CHECK(e[4].message == 0x1f && e[4].position == 2);
    queue_input((u8[]){0, 'K'}, 9);
    CHECK(key_count[0] == 1 && inputs[0][0].wp == 'K' && inputs[0][0].position == 2);
    queue_input((u8[]){192, 0, 0xe5, 0x65}, 9);
    CHECK(key_count[0] == 2 && inputs[0][1].wp == 0x65e5 && inputs[0][1].message == 0x102 &&
          capture_owner == 2 && inputs[0][1].position == 2 && !buttons);
    m = (Message){.a = 2};
    pointer_request(1, &m);
    CHECK(m.value && !capture_owner);
    queue_input((u8[]){129, MovePointer, 159, 95}, 10);
    m = (Message){0};
    pointer_request(0, &m);
    CHECK(m.value && m.b == 319 + (95 << 16));
    CHECK(!valid_record((u8[]){128, 0x11, 0, 0}));
    wide_screen = 1;
    CHECK(!valid_record((u8[]){129, 0x21, 0, 0}));
    CHECK(!valid_record((u8[]){129, 0x41, 0, 128}));
    CHECK(!valid_record((u8[]){129, 0x57, 255, 127}));
    queue_input((u8[]){129, 0x52, 255, 127}, 11);
    CHECK(cursor_position == 1023 + (383 << 16) && buttons == 1);
    m = (Message){.a = 1};
    pointer_request(1, &m);
    queue_input((u8[]){128, 0x51, 1, 2}, 12);
    CHECK(inputs[1][7].position == 257 + (258 << 16) && inputs[1][7].wp == 1);
    queue_input((u8[]){128, 0x53, 0, 0}, 13);
    CHECK(inputs[1][8].message == 0x202 && !buttons);
    quit(0);
}
