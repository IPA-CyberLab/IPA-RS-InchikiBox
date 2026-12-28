// Provision private HKCU values in an in-memory registry for this unit.
// No PE that edits a user's proxy configuration is needed.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 where) {
    say(s);
    hex(where);
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            fail("proxy unit ", __LINE__);                                                         \
    } while (0)
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/heap.h"
static u64 rpc(Message *m) {
    if (m->op == ResolveDns) {
        dns_request(&loopback->dns, m, 0);
        return m->value;
    }
    return registry_operation(0, m);
}
static u32 process_id = 4;
#include "../src/dnsapi.h"
#include "../src/winhttp.h"
static void set(u64 key, const u16 *name, u32 type, const void *data, u32 bytes) {
    Message m = {.op = SetValue, .value = key, .a = type};
    http_reg_name(&m, name);
    memcpy(m.data + m.n, data, bytes);
    m.n += bytes;
    CHECK(!rpc(&m));
}
static void compare(unsigned index, const u16 *value) {
    u64 ptr = load(STACK + 8 * index, 8);
    CHECK(!!ptr == !!value);
    if (!ptr)
        return;
    CHECK(by_handle(ptr) && by_handle(ptr)->kind == GlobalFixed);
    unsigned i = 0;
    do {
        CHECK(load(ptr + 2 * i, 2) == value[i]);
    } while (value[i++]);
    CHECK(!heap_api(ApiGlobalFree, (u64[]){ptr}));
}
void boot(void) {
    static u8 data[HeapBytes];
    static Registry first, second;
    pool = data;
    registry = &first;
    CHECK(!http_user_proxy(STACK) && last_error == 2);
    Message open = {.op = CreateKey, .value = USER_HIVE, .a = KeyAll};
    http_reg_name(&open, u"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings");
    CHECK(!rpc(&open));
    u64 key = open.a;
    const u16 server[] = u"localhost:8888";
    const u16 bypass[] = u"<local>";
    const u16 url[] = u"http://localhost/台本.pac";
    u32 on = 1, off = 0;
    set(key, u"ProxyEnable", 4, &on, 4);
    set(key, u"ProxyServer", 1, server, sizeof server - 2);
    set(key, u"ProxyOverride", 1, bypass, sizeof bypass);
    set(key, u"AutoConfigURL", 1, url, sizeof url);
    for (unsigned i = 0; i < 200; i++) {
        CHECK(http_user_proxy(STACK));
        CHECK(!load(STACK, 4));
        compare(1, url);
        compare(2, server);
        compare(3, bypass);
        CHECK(!block_count && !heaps->used);
    }
    set(key, u"ProxyOverride", 4, &on, 4);
    CHECK(!http_user_proxy(STACK) && last_error == 13 && !block_count);
    set(key, u"ProxyEnable", 4, &off, 4);
    CHECK(http_user_proxy(STACK));
    compare(1, url);
    compare(2, 0);
    compare(3, 0);
    Message close = {.op = CloseKey, .value = key};
    CHECK(!rpc(&close));
    for (unsigned i = 0; i < OpenCount; ++i)
        CHECK(!registry->opened[0][i].key);
    registry = &second;
    CHECK(!http_user_proxy(STACK) && last_error == 2);
    quit(0);
}
