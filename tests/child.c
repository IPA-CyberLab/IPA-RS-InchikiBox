// Broker-level checks bypass worker validation to exercise the trust boundary.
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
static Message launch(void) {
    return (Message){
        .op = Launch, .a = 2, .b = 4, .n = 6, .data = {'X', 0, 0xe5, 0x65, 0x2c, 0x67}};
}
void boot(void) {
    image_paths[1] = (GuestImage){.path = {'C', ':', '\\', 'x'}, .name = 3, .length = 4};
    Message m = launch();
    CHECK(process_request(0, &m) == 5);
    child_mode = 1;
    m = launch();
    CHECK(process_request(1, &m) == 5);
    m = launch();
    m.a = 7;
    CHECK(process_request(0, &m) == 87);
    m = launch();
    m.b = 8;
    CHECK(process_request(0, &m) == 87);
    m = launch();
    m.data[0] = 'y';
    CHECK(process_request(0, &m) == 2);
    m = launch();
    m.data[2] = m.data[3] = 0;
    CHECK(process_request(0, &m) == 87 && !opens[0] && !child.created);
    opens[0] = OpenCount - 1;
    m = launch();
    CHECK(process_request(0, &m) == 4 && !child.created && opens[0] == OpenCount - 1);
    opens[0] = 0;
    m = launch();
    CHECK(!process_request(0, &m) && child.created && !child.started);
    u32 process = m.a, thread = m.b;
    CHECK(m.c == guest_pid(1) && m.value == guest_tid(m.c, 0));
    m = launch();
    CHECK(process_request(0, &m) == 5);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryThreadExit};
    CHECK(process_request(0, &m) == 6);
    m = (Message){.op = ProcessInfo, .value = thread, .a = QueryThreadExit};
    CHECK(process_request(1, &m) == 6);
    m = (Message){.op = ProcessFinished, .a = 0xabcdef20};
    CHECK(process_request(1, &m) == 5);
    child.started = 1;
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(process_request(0, &m) == 87);
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(!process_request(1, &m) && m.n == 4 && decode(m.data, 4) == 0x672c65e5);
    m = (Message){.op = ProcessFinished, .a = 0xabcdef20};
    CHECK(process_request(0, &m) == 5);
    CHECK(!process_request(1, &m));
    CHECK(process_request(1, &m) == 5);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryProcessExit};
    CHECK(!process_request(0, &m) && m.b == 259);
    child.primary = (Completion){.done = 1, .status = 27};
    child_disconnect(1, 0x20);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryProcessExit};
    CHECK(!process_request(0, &m) && m.b == 0xabcdef20);
    m = (Message){.op = ProcessInfo, .value = thread, .a = QueryThreadExit};
    CHECK(!process_request(0, &m) && m.b == 27);
    release_all(0);
    CHECK(!lookup(0, thread) && !lookup(0, process));
    quit(0);
}
