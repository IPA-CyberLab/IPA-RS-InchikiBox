// Direct broker checks include requests impossible through the Win32
// marshaller. The two stores stand for independent sessions.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 n) {
    say(s);
    hex(n);
    quit(254);
}
#define CHECK(t)                                                                                   \
    do {                                                                                           \
        if (!(t))                                                                                  \
            fail("network broker check at line ", __LINE__);                                       \
    } while (0)
static NetStore east, west;
static u64 open_dgram(unsigned owner) {
    Message m = {.op = NetSocket, .a = 2, .b = 2, .c = 17};
    net_request(owner, &m);
    CHECK(!m.error && m.value && m.value < NetLimit);
    return m.value;
}
static void rejected(unsigned owner, Message m, u32 code) {
    net_request(owner, &m);
    CHECK(m.error == code && m.value == ~0ul && !m.n);
}
void boot(void) {
    loopback = &east;
    u64 first = open_dgram(0), second = open_dgram(1);
    Message address = {.op = NetBind, .value = first, .b = 42017, .view = NetLocalAddress};
    rejected(1, address, NetNotSocket);
    Message m = address;
    m.value |= 1ul << 32;
    rejected(0, m, NetNotSocket);
    m = address;
    m.view = 0xc0000201;
    rejected(0, m, NetDenied);
    rejected(0, (Message){.op = NetBind, .value = first, .b = 65536}, NetInvalid);
    m = address;
    CHECK(!net_execute(0, &m));
    m = address;
    m.value = second;
    rejected(1, m, NetAddressInUse);
    m.op = NetConnect;
    m.view = 0x7f000002;
    rejected(1, m, NetDenied);
    Message out = {.op = NetSend, .value = second, .view = NetLocalAddress, .b = 42017, .n = 3};
    out.data[0] = 42;
    out.data[2] = 7;
    m = out;
    m.view = 0x0a000001;
    rejected(1, m, NetDenied);
    m.view = 0xffffffff;
    rejected(1, m, NetDenied);
    m = out;
    m.n = FileBytes + 1;
    rejected(1, m, NetInvalid);
    CHECK(!net_lookup(1, second)->port);
    Message in = {.op = NetReceive, .value = first, .n = 8, .c = 2};
    m = in;
    m.c = ThreadLimit;
    rejected(0, m, NetInvalid);
    m = in;
    CHECK(!net_execute(0, &m) && m.c == ~0u && !net_ready(0, 2));
    m = out;
    CHECK(!net_execute(1, &m) && m.value == 3 && net_ready(0, 2));
    // Same numeric handles, IP and port in another session cannot see the data.
    loopback = &west;
    CHECK(open_dgram(0) == first);
    m = address;
    CHECK(!net_execute(0, &m));
    m = (Message){.op = NetIoctl, .value = first, .a = NetNonblock, .b = 1};
    CHECK(!net_execute(0, &m));
    rejected(0, in, NetWouldBlock);
    loopback = &east;
    m = in;
    m.a = 2;
    CHECK(!net_execute(0, &m) && m.n == 3 && m.b >= 49152 && m.data[0] == 42);
    m = in;
    m.n = 2;
    net_request(0, &m);
    CHECK(m.error == NetTooBig && m.n == 2 && m.data[0] == 42 && m.value == ~0ul);
    for (unsigned i = 0; i < NetPackets + 2; i++) {
        m = out;
        m.data[1] = i;
        CHECK(!net_execute(1, &m));
    }
    for (unsigned i = 0; i < NetPackets; i++) {
        m = in;
        CHECK(!net_execute(0, &m) && m.n == 3 && m.data[1] == i && m.data[2] == 7);
    }
    m = in;
    CHECK(!net_execute(0, &m) && m.c == ~0u && !net_ready(0, 2));
    net_release(0);
    CHECK(net_ready(0, 2) && !net_lookup(0, first) && net_lookup(1, second));
    u64 replacement = open_dgram(0);
    CHECK(first != replacement);
    rejected(0, in, NetNotSocket);
    address.value = replacement;
    CHECK(!net_execute(0, &address));
    for (unsigned i = 2; i < NetSlots; i++)
        open_dgram(i % Clients);
    rejected(0, (Message){.op = NetSocket, .a = 2, .b = 2}, NetNoBuffers);
    net_release(1);
    CHECK(net_lookup(0, replacement));
    quit(0);
}
