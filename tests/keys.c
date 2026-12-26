#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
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
void boot(void) {
    registry = &storage;
    native_keys();
    CHECK(status(0, OpenKey, 0xffffffff80000002ul, u"test") == 6);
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
