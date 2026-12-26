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
// Exercise the broker directly including requests the worker rejects.
static int deferred;
static u32 deliver(unsigned caller, Message *m) {
    return desk_request(caller, m, 123000000, &deferred);
}
static u64 announce(unsigned i) {
    Message m = {.op = PublishWindow, .a = 2, .b = 1, .n = 4, .data = {'A', 0, 0xe5, 0x65}};
    CHECK(!deliver(i, &m) && !deferred && m.value);
    return m.value;
}
void boot(void) {
    Channel *source = channels;
    CHECK(call(Pipe2, source->reply, 0, 0) == 0);
    Message m = {.op = PublishWindow, .a = 2, .n = 1};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = PublishWindow, .a = 0, .n = 2};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = PublishWindow, .a = 128, .n = 128};
    CHECK(deliver(0, &m) == 87);
    m = (Message){.op = PublishWindow, .a = 2, .n = 2, .b = ThreadLimit};
    CHECK(deliver(0, &m) == 87);
    u64 sender = announce(0), receiver = announce(1);
    CHECK(sender != receiver);
    m = (Message){.op = SearchWindow, .a = 2, .c = 3, .n = 4, .data = {'a', 0, 0xe5, 0x65}};
    CHECK(!deliver(1, &m) && m.value == sender);
    m = (Message){.op = IdentifyWindow, .value = receiver};
    CHECK(!deliver(0, &m) && m.value == guest_tid(guest_pid(1), 1) && m.b == guest_pid(1));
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
        CHECK(!deliver(0, &m) && m.value && !deferred);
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
    Message *pending = &source->pending;
    *pending = (Message){
        .op = SendWindow, .value = receiver, .a = CopyWindowData, .n = 16 + WindowPayload};
    encode(pending->data, 8, sender);
    pending->data[15 + WindowPayload] = 42;
    CHECK(!deliver(0, pending) && deferred && sent[1].deadline == 5123000000ul);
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
    CHECK(!window_pending(1));
    *pending = (Message){.op = SendWindow, .value = receiver, .a = 0x8888, .n = 16};
    CHECK(!deliver(0, pending) && deferred);
    retire_window(1, 1);
    CHECK(packet(Read, source->reply[0], &m, 1) && m.op == SendWindow && !m.value &&
          m.error == 1400);
    CHECK(announce(1) != receiver);
    m = (Message){.op = ReadCaption, .value = receiver};
    CHECK(deliver(0, &m) == 1400);
    quit(0);
}
