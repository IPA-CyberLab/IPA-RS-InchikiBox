// Exercise the broker directly. Invalid records must not evict previous data.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 value) {
    say(s);
    hex(value);
    quit(254);
}
#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test))                                                                               \
            fail(#test, __LINE__);                                                                 \
    } while (0)
static u64 open_log(unsigned owner, unsigned kind, const u16 *name) {
    Message m = {.op = LogOpen, .a = kind};
    while (*name) {
        encode(m.data + m.n, 2, *name++);
        m.n += 2;
    }
    CHECK(!log_request(owner, &m) && !m.n && m.value);
    return m.value;
}
static void log_handles(void) {
    u64 first = open_log(1, LogWriter, u"First");
    Message old = {.op = LogClose, .value = first, .a = LogWriter};
    CHECK(log_request(0, &old) == 6);
    Message report = {.op = LogReport, .value = first, .a = 999, .b = 4};
    CHECK(log_request(0, &report) == 6 && !application_events.count);
    for (unsigned i = 1; i < OpenCount; i++)
        CHECK(open_log(0, LogReader, u"Application") != first);
    Message full = {.op = LogOpen, .a = LogWriter, .n = 2, .data = {'x'}};
    CHECK(log_request(1, &full) == 4);
    log_disconnect(1);
    u64 next = open_log(1, LogWriter, u"New");
    CHECK(next != first && next >= LogTags && log_request(1, &old) == 6);
    old.value = next + 1;
    CHECK(log_request(1, &old) == 6);
    old.value = next | (1ul << 32);
    CHECK(log_request(1, &old) == 6);
    CHECK(log_request(1, &report) == 6 && !application_events.count);
    log_disconnect(0);
    log_disconnect(1);
}
static void records(void) {
    u64 writer = open_log(0, LogWriter, u"a");
    u64 reader = open_log(1, LogReader, u"Application");
    u64 system = open_log(1, LogReader, u"System");
    Message m = {.op = LogRead, .value = reader};
    CHECK(log_request(0, &m) == 6 && !m.n);
    CHECK(log_request(1, &m) == 38 && !m.n);
    m = (Message){.op = LogReport, .value = system};
    CHECK(log_request(1, &m) == 6);
    // A record with the smallest nonempty source has room for 4,000
    // binary bytes. Include the leading and trailing length fields.
    m = (Message){.op = LogReport, .value = writer, .b = 4, .view = 4000, .n = 4000};
    m.data[3999] = 0xab;
    CHECK(!log_request(0, &m) && application_events.count == 1);
    m = (Message){.op = LogRead, .value = reader, .a = 1, .c = 1};
    CHECK(!log_request(1, &m) && m.n == FileBytes && decode(m.data, 4) == m.n &&
          decode(m.data + 48, 4) == 4000 && m.data[4091] == 0xab &&
          decode(m.data + 4092, 4) == m.n);
    for (unsigned i = 0; i < LogEntries; i++) {
        m = (Message){.op = LogReport, .value = writer, .a = i, .b = 1, .n = 2, .c = 1};
        CHECK(!log_request(0, &m));
    }
    CHECK(application_events.count == LogEntries && application_events.latest == LogEntries + 1);
    unsigned serial = application_events.latest;
    for (unsigned i = 0; i < 12; i++) {
        m = (Message){.op = LogReport,
                      .value = writer,
                      .a = 123,
                      .b = 2,
                      .n = 4,
                      .c = 1,
                      .data = {'Z', 0, 0, 0}};
        switch (i) {
        case 0:
            m.n = 3;
            break;
        case 1:
            m.c = 0;
            break;
        case 2:
            m.c = 2;
            break;
        case 3:
            m.view = 5;
            break;
        case 4:
            m.data[1] = 0xd8;
            break;
        case 5:
            m.data[1] = 0xdc;
            break;
        case 6:
            m.b = 17;
            break;
        case 7:
            m.c = 17;
            break;
        case 8:
            m.n = m.view = 4001;
            m.c = 0;
            break;
        case 9:
            m.c = 8 << 16;
            break;
        case 10:
            m.n = 8;
            m.c = 8 << 16;
            break;
        case 11:
            m.n = 12;
            m.c = 12 << 16;
            m.data[0] = 1;
            break;
        }
        CHECK(log_request(0, &m) == 87 && !m.n && application_events.latest == serial);
    }
    m = (Message){.op = LogRead, .value = reader};
    CHECK(!log_request(1, &m) && m.a == 2 && m.b == 2 && m.c == serial && !decode(m.data + 20, 4));
    m = (Message){.op = LogInfo, .value = system};
    CHECK(!log_request(1, &m) && !m.a && !m.b);
    m = (Message){.op = LogReport,
                  .value = writer,
                  .a = 51,
                  .b = 2,
                  .n = 6,
                  .c = 1,
                  .data = {0x3d, 0xd8, 0, 0xde, 0, 0}};
    CHECK(!log_request(0, &m));
    log_disconnect(0);
    CHECK(!log_table.handles[number_index(writer, LogBase, LogTags)].kind);
    m = (Message){.op = LogRead, .value = reader, .b = 1};
    CHECK(!log_request(1, &m) && m.a == serial + 1 && decode(m.data + 20, 4) == 51);
    log_disconnect(1);
}
static void notifications(void) {
    u64 reader = open_log(1, LogReader, u"Application");
    u64 system = open_log(1, LogReader, u"System");
    Message object = {.op = OpenEvent};
    object_request(1, &object);
    CHECK(object.value && !object.error);
    SyncObject *target = lookup(1, object.value)->sync;
    Message watch = {.op = LogWatch, .value = reader, .a = object.value};
    CHECK(log_request(0, &watch) == 6 && target->refs == 1);
    watch.b = 7;
    CHECK(log_request(1, &watch) == 87 && target->refs == 1);
    watch.b = 0;
    CHECK(!log_request(1, &watch) && target->refs == 2);
    watch.value = reader;
    CHECK(!log_request(1, &watch) && target->refs == 2);
    Message wait = {.op = BeginWait, .a = 2, .c = RetainSet, .n = 4};
    encode(wait.data, 4, object.value);
    object_request(1, &wait);
    CHECK(wait.value == WaitTimedOut);
    Name name = {u"watch"};
    u8 data[2] = {1, 0};
    CHECK(!log_append(&system_events, &name, 42, 4, 0, data, 0, 0, 0));
    CHECK(try_set(1, 2, &wait.error) == WaitTimedOut);
    CHECK(log_append(&application_events, &name, 41, 4, 1, data, 2, 0, 0) == 87);
    CHECK(try_set(1, 2, &wait.error) == WaitTimedOut);
    CHECK(!log_append(&application_events, &name, 42, 4, 0, data, 0, 0, 0));
    CHECK(!target->signaled && !try_set(1, 2, &wait.error));
    Message cancel = {.op = CancelObjectWait, .a = 2};
    object_request(1, &cancel);
    CHECK(!cancel.error && cancel.b == 1);
    Message close = {.op = LogClose, .value = reader, .a = LogReader};
    CHECK(!log_request(1, &close) && target->refs == 1);
    watch.value = system;
    CHECK(!log_request(1, &watch) && target->refs == 2);
    wait = (Message){.op = BeginWait, .a = 2, .c = RetainSet, .n = 4};
    encode(wait.data, 4, object.value);
    object_request(1, &wait);
    CHECK(wait.value == WaitTimedOut);
    CHECK(!log_append(&application_events, &name, 43, 4, 0, data, 0, 0, 0));
    CHECK(try_set(1, 2, &wait.error) == WaitTimedOut);
    CHECK(!log_append(&system_events, &name, 43, 4, 0, data, 0, 0, 0));
    CHECK(!target->signaled && !try_set(1, 2, &wait.error));
    log_disconnect(1);
    CHECK(target->refs == 1);
    release_all(1);
    CHECK(!target->refs);
}
void boot(void) {
    log_handles();
    records();
    notifications();
    quit(0);
}
