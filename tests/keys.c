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
void boot(void) {
    registry = &storage;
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
