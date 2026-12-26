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
    bus.name.ch[0] = 'x';
    bus.type = 0x8021;
    Message m = {.op = OpenDisk,
                 .n = 10,
                 .c = 3,
                 .a = 1,
                 .data = {'\\', 0, '\\', 0, '.', 0, '\\', 0, 'X', 0}};
    CHECK(device_path(&m) && !check_open(&m));
    m.value = FirstFile;
    CHECK(!device_path(&m));
    m.value = 0;
    m.c |= NativeOpen;
    CHECK(!device_path(&m));
    m.c = 3;
    m.data[8] = '.';
    CHECK(check_open(&m) == 2);
    m.data[8] = 'x';
    bus.handle = DeviceBase + 4;
    CHECK(check_open(&m) == 5);
    bus.access = 1;
    m = (Message){.op = DeviceControl, .a = 0x80216000, .n = 8, .b = 12};
    CHECK(!check_control(&m));
    m.a |= 2;
    CHECK(check_control(&m) == 50);
    m.a = 0x80216000 | 0x8000;
    CHECK(check_control(&m) == 5);
    bus.access = 3;
    CHECK(!check_control(&m));
    m.b = Chunk + 1;
    CHECK(check_control(&m) == 87);
    m = (Message){.op = CompleteIrp, .value = IrpControl, .b = 8, .n = 8};
    CHECK(!valid_completion(&m));
    queue_irp(IrpControl, 4, 8, 0x80216000);
    CHECK(!valid_completion(&m));
    bus.sent = 1;
    CHECK(valid_completion(&m));
    bus.busy = 0; // a completion already delivered to its caller
    CHECK(!valid_completion(&m));
    bus.busy = 1;
    m.n = m.b = 9;
    CHECK(!valid_completion(&m));
    m.n = m.b = 2;
    m.a = 0xc0000023;
    CHECK(!valid_completion(&m));
    m.n = m.b = 0;
    CHECK(valid_completion(&m));
    m.a = 0x103;
    CHECK(!valid_completion(&m));
    bus.major = IrpWrite;
    m.a = 0;
    CHECK(!valid_completion(&m));
    m.value = IrpWrite;
    m.b = 4;
    CHECK(valid_completion(&m));
    m.n = 4;
    CHECK(!valid_completion(&m));
    m.n = 0;
    m.b = 5;
    CHECK(!valid_completion(&m));
    bus.major = IrpClose;
    m.value = IrpClose;
    m.n = m.b = 1;
    bus.output = 0;
    CHECK(!valid_completion(&m));
    quit(0);
}
