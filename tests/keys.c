#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
enum { SlotBytes = 128 * 1024 };
static unsigned state_room(void) {
    return SlotBytes;
}
static const char *expected_fault;
static _Noreturn void fail(const char *what, u64 detail) {
    (void)detail;
    if (expected_fault) {
        unsigned i = 0;
        while (what[i] && what[i] == expected_fault[i])
            i++;
        if (!what[i] && !expected_fault[i])
            quit(0);
    }
    quit(254);
}
#include "../src/regstate.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static Registry storage;
static Message request(unsigned op, u64 key, const u16 *name) {
    Message m = {.op = op, .value = key, .a = KeyAll};
    while (*name) {
        m.data[m.n++] = *name;
        m.data[m.n++] = *name++ >> 8;
    }
    m.b = m.n;
    return m;
}
static unsigned status(unsigned owner, unsigned op, u64 key, const u16 *name) {
    Message m = request(op, key, name);
    return registry_operation(owner, &m);
}
static void machine_views(void) {
    machine_epoch = 713;
    Message m = request(OpenKey, MACHINE_HIVE, u"Software");
    m.a = KeyView32 | KeyView64 | KeyQuery;
    CHECK(registry_operation(1, &m) == 87);
    m = request(OpenKey, MACHINE_HIVE, u"Software");
    CHECK(registry_operation(1, &m) == 5); // requests all access
    CHECK(status(1, CreateKey, MACHINE_HIVE, u"Software\\Test") == 5);
    CHECK(status(1, DeleteKey, MACHINE_HIVE, u"Software") == 5);
    CHECK(status(1, CloseKey, MACHINE_HIVE, u"") == 0);
    for (unsigned i = 0; i < 2; i++) {
        m = request(OpenKey, (u32)MACHINE_HIVE, u"SOFTWARE\\MicROsoft");
        m.a = (i ? KeyView32 : KeyView64) | KeyQuery | KeyEnumerate;
        CHECK(!registry_operation(1, &m));
        unsigned parent = m.a;
        CHECK(status(2, OpenKey, parent, u"Windows NT") == 6);
        m = request(IndexKey, parent, u"");
        m.a = 0;
        CHECK(!registry_operation(1, &m) && m.n == KeySummaryBytes + 20 &&
              decode(m.data, 8) == machine_epoch && decode(m.data + 8, 4) == 1);
        m = request(OpenKey, parent, u"windows nt\\CURRENTversion");
        m.a = KeyQuery;
        CHECK(!registry_operation(1, &m));
        unsigned id = m.a;
        CHECK(!status(1, CloseKey, parent, u""));
        CHECK(status(1, ReadKeyInfo, parent, u"") == 6);
        CHECK(status(1, WatchKey, id, u"") == 50);
        CHECK(status(1, SetValue, id, u"CurrentBuildNumber") == 5);
        CHECK(status(1, DeleteValue, id, u"UBR") == 5);
        CHECK(status(1, DeleteOpenKey, id, u"") == 5);
        m = request(ReadKeyInfo, id, u"");
        CHECK(!registry_operation(1, &m) && decode(m.data + 16, 4) == 5);
        m = request(QueryValue, id, u"ubr");
        m.a = 3;
        m.c = 1;
        CHECK(registry_operation(1, &m) == 234 && m.a == 4 && m.b == 4 && !m.n);
        m = request(QueryValue, id, u"UBR");
        m.a = 4;
        m.c = 1;
        CHECK(!registry_operation(1, &m) && m.n == 4 && decode(m.data, 4) == TargetRevision);
        m = request(ReadValueInfo, id, u"CurrentBuildNumber");
        CHECK(!registry_operation(1, &m) && m.a == 1 && m.n - m.b == 12);
        CHECK(decode(m.data + m.b, 2) == '2' && !decode(m.data + m.n - 2, 2));
        m = request(IndexValue, id, u"");
        m.a = 0;
        CHECK(!registry_operation(1, &m) && m.a == 4 && decode(m.data + m.b, 4) == TargetMajor);
        m = request(IndexValue, id, u"");
        m.a = VersionEntries;
        CHECK(registry_operation(1, &m) == 259);
        CHECK(status(1, QueryValue, id, u"Fake") == 2);
        CHECK(!status(1, CloseKey, id, u""));
        CHECK(status(1, QueryValue, id, u"UBR") == 6);
    }
    CHECK(!state_dirty && !registry->keys[0].children);
    CHECK(status(1, OpenKey, USER_HIVE, u"SOFTWARE") == 2);
    registry_release(1);
    memset(&storage, 0, sizeof storage);
}
static void registry_views(void) {
    Message m = request(CreateKey, USER_HIVE, u"Software\\Classes");
    m.a |= KeyView64;
    CHECK(!registry_operation(2, &m));
    u32 classes = m.a;
    m = request(CreateKey, classes, u"AppID");
    m.a |= KeyView32;
    CHECK(!registry_operation(2, &m));
    m = request(OpenKey, USER_HIVE, u"software\\classes\\appid");
    m.a = KeyQuery | KeyView64;
    CHECK(!registry_operation(3, &m));
    CHECK(registry->opened[3][0].access == KeyQuery);
    CHECK(registry->opened[2][1].key == registry->opened[3][0].key);
    m = request(CreateKey, classes, u"cLsiD\\example");
    m.a |= KeyView32;
    CHECK(registry_operation(2, &m) == 50);
    CHECK(status(2, OpenKey, classes, u"CLSID") == 2);
    m = request(OpenKey, USER_HIVE, u"Software\\Classes");
    m.a |= KeyView32 | KeyView64;
    CHECK(registry_operation(2, &m) == 87);
    registry_release(2);
    registry_release(3);
    memset(&storage, 0, sizeof storage);
}
static void key_slots(void) {
    u32 ids[OpenCount];
    for (unsigned i = 0; i < OpenCount; i++) {
        Message m = request(i ? OpenKey : CreateKey, USER_HIVE, u"反復");
        CHECK(!registry_operation(0, &m) && m.a == KeyBase + i * 4);
        ids[i] = m.a;
    }
    // Capacity is checked before creating any ancestor.
    CHECK(status(0, CreateKey, USER_HIVE, u"未作成\\葉") == 4);
    CHECK(status(1, OpenKey, USER_HIVE, u"未作成") == 2);
    unsigned key = registry->opened[0][0].key;
    CHECK(registry->keys[key].refs == OpenCount);
    u64 old = ids[6];
    for (unsigned i = 0; i < 512; i++) {
        CHECK(!status(0, CloseKey, old, u""));
        CHECK(status(0, CloseKey, old, u"") == 6);
        Message m = request(OpenKey, USER_HIVE, u"反復");
        m.a = i % 2 ? KeyQuery : KeySet;
        CHECK(!registry_operation(0, &m) && m.a >= KeyTags && m.a != old);
        CHECK(status(0, CloseKey, old, u"") == 6 && status(1, CloseKey, m.a, u"") == 6);
        CHECK(status(0, CloseKey, (1ul << 32) | m.a, u"") == 6 && !key_number(m.a + 1));
        CHECK(!key_number(ReusedBase) && !key_number(ServiceTags) && !key_number(DeviceTags));
        CHECK(status(0, QueryValue, m.a, u"x") == (i % 2 ? 2u : 5u));
        old = m.a;
    }
    CHECK(registry->keys[key].refs == OpenCount);
    CHECK(!status(0, DeleteKey, USER_HIVE, u"反復"));
    CHECK(status(0, ReadKeyInfo, old, u"") == 1018);
    registry_release(0);
    CHECK(!registry->keys[key].refs && !registry->keys[key].path.ch[0]);
    memset(&storage, 0, sizeof storage);
}
static void native_keys(void) {
    // Two process-local handle tables, one shared session namespace.
    CHECK(!status(0, CreateKey, USER_HIVE, u"App"));
    CHECK(status(0, CreateRelativeKey, KeyBase, u"missing\\leaf") == 3);
    CHECK(status(0, OpenKey, KeyBase, u"missing") == 2);
    CHECK(!status(0, CreateRelativeKey, KeyBase, u"設定"));
    u64 child = KeyBase + 4;
    CHECK(status(0, DeleteOpenKey, KeyBase, u"") == 5);
    CHECK(status(1, DeleteOpenKey, child, u"") == 6);
    Message m = request(OpenKey, USER_HIVE, u"app\\設定");
    m.a = KeyQuery;
    CHECK(!registry_operation(1, &m));
    m = request(OpenKey, USER_HIVE, u"app\\設定");
    m.a = KeySet;
    CHECK(!registry_operation(1, &m));
    CHECK(status(1, DeleteOpenKey, KeyBase, u"") == 5);
    CHECK(status(1, ReadValueInfo, child, u"value") == 5);
    CHECK(status(1, IndexValue, child, u"") == 5);
    m = request(SetValue, child, u"Mixed");
    m.a = 3;
    m.data[m.n++] = 123;
    CHECK(!registry_operation(1, &m));
    m = request(ReadValueInfo, KeyBase, u"MIXED");
    CHECK(!registry_operation(1, &m) && m.n == 11 && m.b == 10 && m.a == 3 && m.data[0] == 77 &&
          m.data[2] == 105 && m.data[8] == 100 && m.data[10] == 123);
    m = request(IndexValue, child, u"");
    m.a = 1;
    CHECK(registry_operation(0, &m) == 259 && !m.n);
    m = request(IndexValue, child, u"");
    m.a = 0;
    CHECK(!registry_operation(0, &m) && m.n == 11 && m.data[10] == 123);
    m = request(IndexValue, child, u"invalid");
    m.a = 0;
    CHECK(registry_operation(0, &m) == 87 && !m.n);
    CHECK(status(1, DeleteOpenKey, child, u"") == 5);
    CHECK(!status(0, DeleteOpenKey, child, u""));
    CHECK(status(1, ReadValueInfo, KeyBase, u"Mixed") == 1018);
    CHECK(!status(1, CloseKey, KeyBase, u""));
    registry_release(0);
    registry_release(1);
    memset(&storage, 0, sizeof storage);
}
static void key_tree(void) {
    static u8 slot[SlotBytes];
    disk_now = 0x1111222233334444ul;
    CHECK(!status(0, CreateKey, USER_HIVE, u"P"));
    u64 parent = KeyBase;
    disk_now++;
    CHECK(!status(0, CreateKey, parent, u"z\\孫"));
    u64 parent_time = disk_now;
    disk_now++;
    CHECK(!status(0, CreateKey, parent, u"z\\孫\\長い名前"));
    Message m = request(ReadKeyInfo, parent, u"");
    CHECK(!registry_operation(0, &m) && m.n == KeySummaryBytes + 2);
    CHECK(decode(m.data, 8) == parent_time && decode(m.data + 8, 4) == 1 &&
          decode(m.data + 12, 4) == 2 && m.data[KeySummaryBytes] == 'P');
    CHECK(status(0, ReadKeyInfo, parent, u"bad") == 87);
    CHECK(status(0, IndexKey, parent, u"bad") == 87);
    CHECK(status(1, IndexKey, parent, u"") == 6);
    CHECK(!status(0, CreateKey, parent, u"Beta"));
    CHECK(!status(0, CreateKey, parent, u"a"));
    CHECK(!status(0, DeleteKey, parent, u"BETA"));
    m = (Message){.op = IndexKey, .value = parent};
    CHECK(!registry_operation(0, &m) && m.data[KeySummaryBytes] == 'a' &&
          m.n == KeySummaryBytes + 2);
    m = (Message){.op = IndexKey, .value = parent, .a = 1};
    CHECK(!registry_operation(0, &m) && m.data[KeySummaryBytes] == 'z');
    CHECK(decode(m.data + 8, 4) == 1 && decode(m.data + 12, 4) == 2);
    m = (Message){.op = IndexKey, .value = parent, .a = 2};
    CHECK(registry_operation(0, &m) == 259 && !m.n);
    registry_release(0);
    unsigned used = reg_save(slot, 32);
    memset(&storage, 0, sizeof storage);
    CHECK(reg_load(slot, 32, used) == used);
    CHECK(!status(0, OpenKey, USER_HIVE, u"p"));
    m = request(ReadKeyInfo, parent, u"");
    CHECK(!registry_operation(0, &m) && decode(m.data, 8) == disk_now);
    CHECK(decode(m.data + 8, 4) == 2 && decode(m.data + 12, 4) == 8);
    memset(&storage, 0, sizeof storage);
    // Previous on-disk format: a key id, a 16-bit count and its UTF-16 name.
    encode(slot + 28, 4, 1);
    encode(slot + 32, 2, 2);
    encode(slot + 34, 2, 1);
    encode(slot + 36, 2, 'Q');
    CHECK(reg_load(slot, 32, 38) == 38);
    CHECK(registry->keys[2].path.ch[0] == 'Q' && !registry->keys[2].written);
    memset(&storage, 0, sizeof storage);
}
static void invalid_snapshot(char kind) {
    static u8 slot[SlotBytes];
    CHECK(!status(0, CreateKey, USER_HIVE, u"X"));
    unsigned used = reg_save(slot, 32);
    memset(&storage, 0, sizeof storage);
    if (kind == 's') {
        expected_fault = "short state key metadata";
        used = 32 + 4 + KeyExtraBytes - 1;
    } else if (kind == 'c') {
        expected_fault = "invalid state key maxima";
        encode(slot + 32 + 12, 2, NameUnits);
    } else if (kind == 'v') {
        expected_fault = "invalid state key maxima";
        encode(slot + 32 + 16, 2, ValueBytes + 1);
    } else if (kind == 'e') {
        expected_fault = "state key maxima without entries";
        encode(slot + 32 + 14, 2, 2);
    }
    reg_load(slot, 32, used);
    quit(253);
}
void boot(long *args) {
    registry = &storage;
    if (args[0] == 2)
        invalid_snapshot(*(char *)args[2]);
    machine_views();
    registry_views();
    key_slots();
    native_keys();
    key_tree();
    CHECK(status(0, OpenKey, MACHINE_HIVE, u"test") == 2);
    CHECK(status(0, OpenKey, 0xffffffff80000003ul, u"test") == 6);
    CHECK(status(0, OpenKey, USER_HIVE, u"a") == 2);
    CHECK(status(0, CreateKey, USER_HIVE, u"a\\\\b") == 87);
    CHECK(status(0, CreateKey, USER_HIVE, u"設定\\") == 87);
    CHECK(status(0, CreateKey, USER_HIVE, u"A\\設定") == 0);
    CHECK(status(1, OpenKey, KeyBase, u"設定") == 6);
    CHECK(status(1, OpenKey, USER_HIVE, u"a\\設定") == 0);
    CHECK(status(0, DeleteKey, USER_HIVE, u"a") == 5);
    Message m = request(SetValue, KeyBase, u"Width");
    m.a = 4;
    m.data[m.n++] = 9;
    CHECK(registry_operation(0, &m) == 87);
    m.n = m.b + 4;
    CHECK(!registry_operation(0, &m));
    m = request(QueryValue, KeyBase, u"wIdth");
    m.a = 3;
    m.c = 1;
    CHECK(registry_operation(1, &m) == 234 && m.n == 0 && m.b == 4);
    m = request(QueryValue, KeyBase, u"width");
    m.a = 4;
    m.c = 1;
    CHECK(!registry_operation(1, &m) && m.n == 4 && m.data[0] == 9);
    CHECK(!status(1, DeleteKey, USER_HIVE, u"a\\設定"));
    CHECK(status(0, QueryValue, KeyBase, u"width") == 1018);
    CHECK(status(1, OpenKey, USER_HIVE, u"a\\設定") == 1018);
    release_all(0);
    release_all(1);
    CHECK(status(0, QueryValue, KeyBase, u"width") == 6);
    CHECK(status(1, OpenKey, USER_HIVE, u"a\\設定") == 2);
    CHECK(!status(1, OpenKey, USER_HIVE, u"a"));
    CHECK(status(1, CloseKey, KeyBase, u"") == 6);
    for (unsigned i = 0; i < KeyLimit - 2; i++) {
        u16 label[] = {u'あ' + i, 0};
        CHECK(!status(0, CreateKey, USER_HIVE, label));
    }
    CHECK(status(0, CreateKey, USER_HIVE, u"b\\c") == 8);
    CHECK(status(0, OpenKey, USER_HIVE, u"b") == 2);
    CHECK(!status(0, CreateKey, USER_HIVE, u"b"));
    CHECK(status(0, CreateKey, USER_HIVE, u"c") == 8);
    CHECK(status(0, DeleteValue, KeyBase + 4, u"x") == 2);
    for (unsigned i = 0; i < ValueLimit + 1; i++) {
        u16 label[] = {u'ぁ' + i, 0};
        m = request(SetValue, KeyBase + 4, label);
        m.a = 3;
        m.n += ValueBytes;
        CHECK(registry_operation(0, &m) == (i < ValueLimit ? 0 : 8));
    }
    quit(0);
}
