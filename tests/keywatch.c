// Exercise the broker directly. Identical handle numbers and issuer
// slots in different clients must never select one another's events.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static Message ask(unsigned owner, Message m) {
    object_request(owner, &m);
    return m;
}
static Message key(unsigned owner, unsigned op, u64 parent, const u16 *name, u32 rights) {
    Message m = {.op = op, .value = parent, .a = rights};
    while (*name) {
        encode(m.data + m.n, 2, *name++);
        m.n += 2;
    }
    m.b = m.n;
    return ask(owner, m);
}
static u32 write(unsigned owner, u32 key, u32 n) {
    Message m = {.op = SetValue, .value = key, .a = 4, .n = 4};
    encode(m.data, 4, n);
    return ask(owner, m).value;
}
static void drop(unsigned owner, u32 h) {
    CHECK(ask(owner, (Message){.op = CloseObject, .value = h}).value);
}
static void close_key_number(unsigned owner, u32 h) {
    CHECK(!ask(owner, (Message){.op = CloseKey, .value = h}).value);
}
static void isolate(void) {
    u32 h = key(0, CreateKey, USER_HIVE, u"右", KeyAll).a;
    u32 other = key(1, CreateKey, USER_HIVE, u"左", KeyAll).a;
    CHECK(other == h && h == KeyBase);
    Message open = {.op = OpenEvent, .a = 1, .b = 1};
    u32 a = ask(0, open).value, b = ask(1, open).value;
    CHECK(a == b && a == FirstFile);
    SyncObject *one = lookup(0, a)->sync, *two = lookup(1, b)->sync;
    CHECK(one != two && one->signaled && two->signaled);
    Message listen = {
        .op = WatchKey, .value = h, .a = KeyValuesChanged, .b = 2, .c = 3, .completion_event = a};
    Message bad = listen;
    bad.n = 1;
    CHECK(ask(0, bad).value == 87);
    bad = listen;
    bad.c = ThreadLimit;
    CHECK(ask(0, bad).value == 87);
    bad = listen;
    bad.b = 6;
    CHECK(ask(0, bad).value == 87);
    bad = listen;
    bad.a = 0x80000000u;
    CHECK(ask(0, bad).value == 87);
    bad = listen;
    bad.completion_event = 0xffffffffu;
    CHECK(ask(0, bad).value == 6);
    u32 limited = ask(0, (Message){.op = CopyHandle, .value = a, .c = 1, .b = CanWait}).value;
    bad.completion_event = limited;
    CHECK(ask(0, bad).value == 5);
    drop(0, limited);
    bad = listen;
    bad.value = key(0, OpenKey, USER_HIVE, u"右", KeyQuery).a;
    CHECK(ask(0, bad).value == 5 && one->refs == 1 && one->signaled);
    CHECK(!observing[0] && !observing[1]);
    CHECK(!ask(0, listen).value && !ask(1, listen).value);
    CHECK(!one->signaled && !two->signaled && one->refs == 2 && two->refs == 2);
    CHECK(write(0, bad.value, 1) == 5 && !one->signaled);
    close_key_number(0, bad.value);
    CHECK(!one->signaled);
    CHECK(!write(0, h, 1) && one->signaled && !two->signaled);
    CHECK(!observing[0] && observing[1] && one->refs == 1);
    CHECK(!ask(0, listen).value);
    drop(0, a);
    u32 next = ask(0, (Message){.op = OpenEvent}).value;
    CHECK(lookup(0, next)->sync != one && one->refs == 1);
    close_key_number(0, h);
    CHECK(!one->refs && !lookup(0, next)->sync->signaled && !two->signaled);
    retire_thread(1, 3);
    CHECK(two->signaled && two->refs == 1);
    CHECK(ask(1, listen).value == 87);
    listen.c = 4;
    listen.a |= KeyIndependent;
    CHECK(!ask(1, listen).value);
    retire_thread(1, 4);
    CHECK(!two->signaled && two->refs == 2);
    CHECK(!write(1, other, 5) && two->signaled && two->refs == 1);
    registry_release(0);
    registry_release(1);
    drop(0, next);
    drop(1, b);
    CHECK(!observing[0] && !observing[1] && !two->refs);
}
static void blocking(void) {
    u32 root = key(0, CreateKey, USER_HIVE, u"共有", KeyAll).a;
    u32 leaf = key(1, CreateKey, USER_HIVE, u"共有\\設定", KeyAll).a;
    Message m = {.op = WatchKey, .value = root, .a = KeyValuesChanged, .b = 1, .c = 2};
    CHECK(!ask(0, m).value && ask(0, m).value == 87);
    CHECK(!key_resume(0, 2) && key_resume(1, 2) < 0);
    CHECK(!write(1, leaf, 44) && key_resume(0, 2) == 1 && key_resume(0, 2) < 0);
    CHECK(!ask(0, m).value);
    retire_thread(0, 2);
    CHECK(key_resume(0, 2) < 0 && !observing[0]);
    registry_release(0);
    registry_release(1);
}
static void pressure(void) {
    u32 h = key(0, OpenKey, USER_HIVE, u"共有", KeyNotify).a;
    u32 e = ask(0, (Message){.op = OpenEvent}).value;
    SyncObject *event = lookup(0, e)->sync;
    Message m = {.op = WatchKey, .value = h, .a = KeyNamesChanged, .b = 2, .completion_event = e};
    for (unsigned i = 0; i < KeyObservers; i++)
        CHECK(!ask(0, m).value);
    CHECK(ask(0, m).value == 8 && event->refs == 1 + KeyObservers);
    CHECK(!key(1, CreateKey, USER_HIVE, u"共有\\追加", KeyAll).value);
    CHECK(event->signaled && event->refs == 1 && !observing[0]);
    CHECK(!ask(0, m).value && !event->signaled);
    registry_release(0);
    registry_release(1);
    drop(0, e);
    CHECK(!event->refs && !observing[0] && !observing[1]);
}
static void machine_views(void) {
    static Registry data;
    registry = &data;
    const Name samples[] = {{u"Software"}, {u"Software\\Zoo"}, {u"Software\\Classes"},
                            {u"Software\\Classes\\Sample"}, {u"Software\\Alpha"}};
    for (unsigned i = 0; i < sizeof samples / sizeof(*samples); i++) {
        CHECK(machine_software(samples + i));
        data.keys[i + 1] = (RegistryKey){.path = samples[i], .machine = 1};
    }
    data.keys[1].children = 3;
    data.keys[1].max_child = 7;
    data.values[0] = (RegistryValue){.key = 4, .type = 4, .size = 4, .data = {6}};
    count_key_value(data.values, 1);
    CHECK(!machine_software(machine_keys + 2) && !machine_software(machine_keys + 3));
    CHECK(!machine_software(&(Name){u"SYSTEM\\Config"}));
    CHECK(!find_key(samples) && !find_key(samples + 3) && !child_index(0, 0));
    unsigned read = KeyQuery | KeyEnumerate;
    Message open = key(0, OpenKey, MACHINE_HIVE, u"Software", read);
    CHECK(!open.value);
    u32 root = open.a;
    Message summary = ask(0, (Message){.op = ReadKeyInfo, .value = root});
    CHECK(!summary.value && decode(summary.data + 8, 4) == 4 && decode(summary.data + 12, 4) == 18);
    const char *names[] = {"Alpha", "Classes", "Microsoft", "Zoo"};
    for (unsigned i = 0; i < 4; i++) {
        Message row = ask(0, (Message){.op = IndexKey, .value = root, .a = i});
        CHECK(!row.value);
        unsigned j = 0;
        while (names[i][j]) {
            CHECK(decode(row.data + KeySummaryBytes + 2 * j, 2) == (unsigned)names[i][j]);
            j++;
        }
        CHECK(row.n == KeySummaryBytes + j * 2);
    }
    CHECK(ask(0, (Message){.op = IndexKey, .value = root, .a = 4}).value == 259);
    CHECK(key(0, OpenKey, root, u"Alpha", KeySet).value == 5);
    CHECK(key(0, OpenKey, root, u"Zoo", read | KeyView32).value == 2);
    Message classes = key(0, OpenKey, root, u"classes", read);
    CHECK(!classes.value);
    Message app = key(0, OpenKey, classes.a, u"SAMPLE", read);
    CHECK(!app.value && write(0, app.a, 42) == 5);
    Message alias = key(0, OpenKey, CLASSES_HIVE, u"Sample", read);
    CHECK(!alias.value);
    Message value = ask(0, (Message){.op = QueryValue, .value = alias.a, .c = 1, .a = 4});
    CHECK(!value.value && value.a == 4 && value.n == 4 && value.data[0] == 6);
    CHECK(key(1, OpenKey, USER_HIVE, u"Software\\Classes\\Sample", read).value == 2);
    CHECK(!key(1, CreateKey, USER_HIVE, u"Software\\Classes", KeyAll).value);
    CHECK(key(0, OpenKey, CLASSES_HIVE, u"Sample", read).value == 50);
    CHECK(!key(1, DeleteKey, USER_HIVE, u"Software\\Classes", 0).value);
    CHECK(registry->keys[4].machine && data.values[0].key == 4);
    registry_release(0);
    registry_release(1);
}
void boot(void) {
    static Registry data;
    registry = &data;
    isolate();
    blocking();
    pressure();
    machine_views();
    quit(0);
}
