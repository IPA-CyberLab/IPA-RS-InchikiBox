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
    return (Message){.op = Launch,
                     .a = 2,
                     .b = 4,
                     .n = 10,
                     .value = 4,
                     .data = {'X', 0, 0xe5, 0x65, 0x2c, 0x67}};
}
static Message redirect(u64 in, u64 out, u64 err) {
    Message m = launch();
    m.c = 3;
    encode(m.data + m.n, 8, in);
    encode(m.data + m.n + 8, 8, out);
    encode(m.data + m.n + 16, 8, err);
    m.n += 24;
    return m;
}
static Message object(u32 op, u64 h, u32 mask, u32 flags) {
    Message m = {.op = op, .value = h, .a = mask, .b = flags};
    object_request(0, &m);
    return m;
}
void boot(void) {
    static PipeStore store;
    pipe_store = &store;
    image_paths[1] = (GuestImage){.path = {'C', ':', '\\', 'x'}, .name = 3, .length = 4};
    Message m = launch();
    CHECK(process_request(0, &m) == 5);
    child_mode = 1;
    m = launch();
    CHECK(process_request(1, &m) == 5);
    m = launch();
    m.value = ~0ul;
    CHECK(process_request(0, &m) == 87 && !child.created);
    m = launch();
    m.data[8] = 1;
    CHECK(process_request(0, &m) == 87 && !child.created);
    m = launch();
    const u16 duplicate[] = u"A=b\0a=c\0";
    memcpy(m.data + 6, duplicate, sizeof duplicate);
    m.value = sizeof duplicate;
    m.n = 6 + sizeof duplicate;
    CHECK(process_request(0, &m) == 87 && !child.created);
    m = launch();
    m.a = 7;
    CHECK(process_request(0, &m) == 87);
    m = launch();
    m.b = 8;
    CHECK(process_request(0, &m) == 87);
    m = launch();
    m.inherit = 0x4000;
    CHECK(process_request(0, &m) == 87 && !child.created);
    m = launch();
    m.data[0] = 'y';
    CHECK(process_request(0, &m) == 2);
    m = launch();
    m.data[2] = m.data[3] = 0;
    CHECK(process_request(0, &m) == 87 && !opens[0] && !child.created);
    for (unsigned i = 0; i < OpenCount - 1; i++)
        handles[0][i].completion = &child.primary;
    opens[0] = OpenCount - 1;
    m = launch();
    CHECK(process_request(0, &m) == 4 && !child.created && opens[0] == OpenCount - 1);
    memset(handles[0], 0, sizeof handles[0]);
    opens[0] = 0;
    // A forged packet must not give the child any capabilities. Leave
    // holes for the parent's write and read ends in the child table.
    Message a = {.op = AnonymousPipe, .inherit = 1}, b = a;
    object_request(0, &a);
    object_request(0, &b);
    CHECK(a.value && b.value && opens[0] == 4);
    u64 in = a.a, out = b.b;
    CHECK(object(HandleAttributes, a.b, 1, 0).value && object(HandleAttributes, b.a, 1, 0).value);
    u64 err = object(CopyHandle, out, 1, 0).value;
    CHECK(err && err != out && object(HandleAttributes, err, 0, 0).a == 1);
    CHECK(object(HandleAttributes, err, 4, 1).error == 87 &&
          object(CopyHandle, 4, 1, 0).error == 6);
    CHECK(object(HandleAttributes, err, 2, 2).a == 3 && object(CloseObject, err, 0, 0).error == 6);
    CHECK(object(HandleAttributes, err, 2, 0).a == 1);
    NamedPipe *rx = lookup(0, in)->pipe, *tx = lookup(0, out)->pipe;
    m = redirect(4, out, err);
    CHECK(process_request(0, &m) == 6);
    m = redirect(in | (1ul << 32), out, err);
    CHECK(process_request(0, &m) == 6);
    m = redirect(in, a.b, err);
    CHECK(process_request(0, &m) == 5);
    m = redirect(out, out, err);
    CHECK(process_request(0, &m) == 5);
    m = redirect(in, out, err);
    m.c = 2;
    CHECK(process_request(0, &m) == 87);
    m = redirect(in, out, err);
    m.n = 22;
    CHECK(process_request(0, &m) == 87);
    CHECK(!opens[1] && !child.created && tx->refs[1] == 2 && rx->refs[0] == 1);
    Message event = {.op = OpenEvent, .inherit = 1};
    object_request(0, &event);
    static SectionStore pages;
    section_store = &pages;
    Message section = {.op = CreateSection, .inherit = 1, .a = 4, .b = 4096};
    object_request(0, &section);
    CHECK(event.value && section.value);
    SyncObject *signal = lookup(0, event.value)->sync;
    Section *page = lookup(0, section.value)->section;
    CHECK(signal->refs == 1 && page->refs == 1 && page->handles == 1);
    // A malformed name or a missing directory must not grant any of
    // the otherwise valid inheritable objects to the suspended process.
    m = launch();
    m.value |= 4ul << 32;
    encode(m.data + m.n, 4, 0x002e002e);
    m.n += 4;
    CHECK(process_request(0, &m) == 87 && !child.created);
    m = launch();
    m.value |= 2ul << 32;
    encode(m.data + m.n, 2, 'D');
    m.n += 2;
    m.c = 1;
    CHECK(process_request(0, &m) == 267 && !child.created && !opens[1] && signal->refs == 1);
    m = (Message){.op = CreateFolder, .n = 2, .data = {'D', 0}};
    object_request(0, &m);
    CHECK(m.value);
    m = redirect(in, out, err);
    memmove(m.data + m.n - 22, m.data + m.n - 24, 24);
    encode(m.data + m.n - 24, 2, 'D');
    m.n += 2;
    m.value |= 2ul << 32;
    m.inherit = 0x8003;
    CHECK(!process_request(0, &m) && child.created && !child.started);
    Message remove = (Message){.op = RemoveFolder, .n = 2, .data = {'d', 0}};
    object_request(0, &remove);
    CHECK(!remove.value && remove.error == 32);
    CHECK(signal->refs == 2 && page->refs == 2 && page->handles == 2 &&
          lookup(1, event.value)->sync == signal && lookup(1, section.value)->section == page);
    CHECK(!lookup(1, a.b) && !lookup(1, b.a) && tx->refs[1] == 4 && rx->refs[0] == 2);
    CHECK(lookup(1, in)->pipe == rx && lookup(1, out)->pipe == tx && lookup(1, err)->pipe == tx);
    CHECK(object(CloseObject, in, 0, 0).value && object(CloseObject, out, 0, 0).value &&
          object(CloseObject, err, 0, 0).value && rx->refs[0] == 1 && tx->refs[1] == 2);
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
    m = (Message){.op = CommandLine, .n = 9};
    CHECK(process_request(1, &m) == 87 && !m.n && !m.value);
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(process_request(0, &m) == 87);
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(!process_request(1, &m) && m.n == 10 && m.value == (2ul << 32 | 4) &&
          decode(m.data + 8, 2) == 'D' && !decode(m.data + 4, 4) &&
          decode(m.data, 4) == 0x672c65e5);
    CHECK(m.a == in && m.b == out && m.c == err && m.inherit == 0x8003);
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
    release_all(1);
    CHECK(signal->refs == 1 && page->refs == 1 && page->handles == 1);
    CHECK(!rx->refs[0] && !tx->refs[1] && rx->state == PipeClosing && tx->state == PipeClosing);
    release_all(0);
    CHECK(!signal->refs && !page->refs && !page->handles);
    CHECK(!rx->state && !tx->state);
    CHECK(!lookup(0, thread) && !lookup(0, process));
    quit(0);
}
