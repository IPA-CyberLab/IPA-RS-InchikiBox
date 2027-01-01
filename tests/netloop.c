// Direct broker checks include requests impossible through the Win32
// marshaller. The two stores stand for independent sessions.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
#include "../src/ipnumber.h"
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
static u64 stream(unsigned owner) {
    Message m = {.op = NetSocket, .a = 2, .b = 1, .c = 6};
    net_request(owner, &m);
    CHECK(!m.error && m.value && m.value < NetLimit);
    return m.value;
}
static void streams_test(void) {
    loopback = &west;
    u64 server = stream(0), client = stream(1);
    Message call = {.op = NetConnect, .value = client, .b = 42017, .view = NetLocalAddress};
    rejected(1, call, NetRefused);
    Message m = call;
    m.view = 0xc0000201;
    rejected(1, m, NetDenied);
    m = (Message){.op = NetBind, .value = server, .b = 42017, .view = NetLocalAddress};
    CHECK(!net_execute(0, &m)); // TCP and UDP have separate port spaces
    m = (Message){.op = NetListen, .value = server, .a = 1};
    CHECK(!net_execute(0, &m));
    Message accept_one = {.op = NetAccept, .value = server, .c = 0};
    m = accept_one;
    CHECK(!net_execute(0, &m) && m.c == ~0u && !net_ready(0, 0));
    m = call;
    CHECK(!net_execute(1, &m) && net_ready(0, 0));
    rejected(1, call, NetConnected);
    u64 pending = net_lookup(1, client)->peer->id;
    CHECK(!net_lookup(0, pending));
    Message option = {
        .op = NetSetOption, .value = pending, .a = NetSocketLevel, .b = NetRcvBuffer, .c = 5};
    rejected(0, option, NetNotSocket);
    rejected(1, option, NetNotSocket);
    m = call;
    m.value = stream(2);
    rejected(2, m, NetRefused);
    m = accept_one;
    CHECK(!net_execute(0, &m) && m.value == pending && m.b && net_lookup(0, pending));
    CHECK(!net_lookup(1, pending));
    rejected(1, option, NetNotSocket);
    m = option;
    CHECK(!net_execute(0, &m));
    m = option;
    m.n = 1;
    rejected(0, m, NetInvalid);
    m = option;
    m.c = ~0u;
    rejected(0, m, NetInvalid);
    m = option;
    m.op = NetGetOption;
    CHECK(!net_execute(0, &m) && !m.value && m.c == 5);
    m = (Message){.op = NetSend, .value = client, .n = 8};
    CHECK(!net_execute(1, &m) && m.value == 5);
    m = (Message){.op = NetSend, .value = client, .n = 2};
    CHECK(!net_execute(1, &m) && m.c == ~0u && !net_ready(1, 0));
    m = option;
    m.c = 4;
    rejected(0, m, NetNoBuffers);
    CHECK(!net_ready(1, 0));
    m = option;
    m.c = FileBytes;
    CHECK(!net_execute(0, &m) && net_ready(1, 0));
    m = (Message){.op = NetReceive, .value = pending, .n = 6};
    CHECK(!net_execute(0, &m) && m.value == 5);
    u64 delivered = west.rx_bytes, submitted = west.tx_packets;
    Message send = {.op = NetSend, .value = client, .n = FileBytes};
    send.data[0] = 9;
    m = send;
    CHECK(!net_execute(1, &m) && m.value == FileBytes);
    m = send;
    CHECK(!net_execute(1, &m) && m.c == ~0u && !net_ready(1, 0));
    m = (Message){.op = NetReceive, .value = pending, .n = 1};
    CHECK(!net_execute(0, &m) && m.n == 1 && m.data[0] == 9 && net_ready(1, 0));
    m = send;
    CHECK(!net_execute(1, &m) && m.value == 1);
    m = (Message){.op = NetShutdown, .value = client, .a = 1};
    CHECK(!net_execute(1, &m));
    rejected(1, send, NetShutdownError);
    CHECK(west.rx_bytes == delivered + FileBytes + 1 && west.tx_packets == submitted + 2);
    m = (Message){.op = NetReceive, .value = pending, .n = FileBytes};
    CHECK(!net_execute(0, &m) && m.n == FileBytes && m.data[FileBytes - 1] == 9);
    m = (Message){.op = NetReceive, .value = pending, .n = FileBytes};
    CHECK(!net_execute(0, &m) && !m.n && !m.c);
    m = call;
    m.value = stream(3);
    u64 unaccepted = m.value;
    CHECK(!net_execute(3, &m));
    net_release(0);
    CHECK(net_lookup(3, unaccepted)->reset && !net_lookup(3, unaccepted)->peer);
    rejected(3, (Message){.op = NetSend, .value = unaccepted, .n = 2}, NetReset);
    for (unsigned i = 0; i < Clients; ++i)
        net_release(i);
    for (unsigned i = 0; i < NetSlots; ++i)
        CHECK(!loopback->endpoints[i].id);
}
static void dns_test(void) {
    DnsCache active = {0}, idle = {0};
    const u64 t = 200 * DNS_SECOND;
    Message query = {.op = ResolveDns, .n = 10, .a = 1, .b = DnsCacheOnly, .data = "LOCALHOST"};
    dns_seed(&active, t);
    Message m = query;
    dns_request(&active, &m, t + DNS_SECOND);
    CHECK(!m.value && !m.n && m.c == 1 && m.b == 59 && m.a == DnsLocal);
    m = query;
    dns_request(&idle, &m, t + DNS_SECOND);
    CHECK(m.value == DnsNoData && !m.n && !m.a && !m.b && !m.c);
    m = query;
    dns_request(&active, &m, t + DnsLife * DNS_SECOND);
    CHECK(m.value == DnsNoData);
    m = query;
    m.b = 0;
    dns_request(&active, &m, t + DnsLife * DNS_SECOND);
    CHECK(!m.value && m.b == DnsLife);
    m = query;
    dns_request(&active, &m, t + (DnsLife + 4) * DNS_SECOND);
    CHECK(!m.value && m.b == DnsLife - 4);
    m = query;
    m.a = DnsTypeAaaa;
    dns_request(&active, &m, t + (DnsLife + 4) * DNS_SECOND);
    CHECK(m.value == DnsNoData);
    m = query;
    m.a = DnsTypeAaaa;
    m.b = DnsBypass;
    dns_request(&active, &m, t + (DnsLife + 5) * DNS_SECOND);
    CHECK(!m.value && m.c == DnsTypeAaaa && m.a == DnsLocal6 && m.b == DnsLife);
    m = query;
    dns_request(&active, &m, t + (DnsLife + 7) * DNS_SECOND);
    CHECK(!m.value && m.c == DnsTypeA && m.a == DnsLocal && m.b == DnsLife - 7);
    m = query;
    m.a = DnsTypeAaaa;
    dns_request(&active, &m, t + (2 * DnsLife + 2) * DNS_SECOND);
    CHECK(!m.value && m.c == DnsTypeAaaa && m.a == DnsLocal6 && m.b == 3);
    m = query;
    dns_request(&active, &m, t + (2 * DnsLife + 2) * DNS_SECOND);
    CHECK(m.value == DnsNoData);
    m = query;
    m.n = 9;
    dns_request(&active, &m, t);
    CHECK(m.value == 123);
    m = query;
    m.n = sizeof m.data;
    dns_request(&active, &m, t);
    CHECK(m.value == 123);
    m = query;
    m.n++;
    dns_request(&active, &m, t);
    CHECK(m.value == DnsBadName);
    m = query;
    m.b = DnsWire;
    dns_request(&active, &m, t);
    CHECK(m.value == DnsOffline);
}
// A local address tag must never cross a socket family or an owner
// boundary. Include the accepted endpoint and the last issuable IDs.
static void ipv6_test(void) {
    loopback = &west;
    Message m = {.op = NetSocket, .a = 23, .b = 2, .c = 17};
    CHECK(!net_execute(0, &m));
    u64 v6 = m.value, v4 = open_dgram(0);
    CHECK(net_family(v6) == 23 && net_family(v4) == 2 && v4 != v6);
    rejected(1, (Message){.op = NetBind, .value = v6, .b = 41001}, NetNotSocket);
    rejected(0, (Message){.op = NetConnect, .value = v6, .view = 42, .b = 41001}, NetDenied);
    rejected(0, (Message){.op = NetSocket, .a = 24, .b = 1}, NetFamily);
    m = (Message){.op = NetBind, .value = v6, .b = 41001};
    CHECK(!net_execute(0, &m));
    m = (Message){.op = NetBind, .value = v4, .b = 41001};
    CHECK(!net_execute(0, &m));
    m = (Message){.op = NetSend, .value = v6, .view = NetLocalAddress, .b = 41001, .n = 1};
    CHECK(!net_execute(0, &m) && m.value == 1);
    CHECK(net_lookup(0, v6)->count == 1 && !net_lookup(0, v4)->count);
    net_udp_state(&m);
    CHECK(m.n == UdpStateBytes && decode(m.data + UdpCounterBytes, 8) == 1 &&
          decode(m.data + UdpCounterBytes + 8, 8) == 1);
    CHECK(decode(m.data + UdpTableOffset, 2) == 41001 && m.data[UdpTableOffset + 2] == NetInet6 &&
          decode(m.data + UdpTableOffset + 4, 2) == 41001 && m.data[UdpTableOffset + 6] == NetInet);
    CHECK(!m.data[UdpTableOffset + 3] && !m.data[UdpTableOffset + 7]);
    m = (Message){.op = ReadUdpState, .a = 1, .b = 1, .value = 1};
    net_udp_state(&m);
    CHECK(m.data[UdpTableOffset + 3] == guest_pid(0) && m.data[UdpTableOffset + 7] == guest_pid(0));
    // The claimed PID cannot select a different owner or a new store.
    m = (Message){.op = ReadUdpState, .a = 1, .b = guest_pid(1), .value = v4};
    net_udp_state(&m);
    CHECK(m.data[UdpTableOffset + 3] == guest_pid(0) && m.data[UdpTableOffset + 7] == guest_pid(0));
    m = (Message){.op = ReadUdpState, .a = 2};
    net_udp_state(&m);
    CHECK(!m.data[UdpTableOffset + 3] && !m.data[UdpTableOffset + 7]);
    for (unsigned i = UdpTableOffset + 8; i < UdpStateBytes; ++i)
        CHECK(!m.data[i]);
    net_release(0);
    m = (Message){.op = NetSocket, .a = 23, .b = 1, .c = 6};
    CHECK(!net_execute(0, &m));
    u64 host = m.value;
    m = (Message){.op = NetBind, .value = host, .b = 41001};
    CHECK(!net_execute(0, &m));
    m = (Message){.op = NetListen, .value = host, .a = 1};
    CHECK(!net_execute(0, &m));
    rejected(1,
             (Message){.op = NetConnect, .value = stream(1), .view = NetLocalAddress, .b = 41001},
             NetRefused);
    m = (Message){.op = NetSocket, .a = 23, .b = 1, .c = 6};
    CHECK(!net_execute(1, &m));
    u64 client = m.value;
    m = (Message){.op = NetConnect, .value = client, .view = NetLocalAddress, .b = 41001};
    CHECK(!net_execute(1, &m));
    m = (Message){.op = NetAccept, .value = host};
    CHECK(!net_execute(0, &m) && net_family(m.value) == 23);
    CHECK(net_lookup(0, m.value)->peer == net_lookup(1, client) && !net_lookup(1, m.value));
    net_release(0);
    net_release(1);
    loopback->next[1] = (NetLimit - NetV6Base) / 4 - 1;
    m = (Message){.op = NetSocket, .a = 23, .b = 2};
    CHECK(!net_execute(0, &m) && m.value == NetLimit - 4);
    rejected(0, (Message){.op = NetSocket, .a = 23, .b = 2}, NetNoBuffers);
    loopback->next[0] = (NetV6Base - NetBase) / 4 - 1;
    CHECK(open_dgram(0) == NetV6Base - 4);
    rejected(0, (Message){.op = NetSocket, .a = 2, .b = 2}, NetNoBuffers);
    memset(loopback, 0, sizeof(*loopback));
}
static void numeric_test(void) {
    const char *bad[] = {"",
                         ":",
                         ":::",
                         "1:2:3:4:5:6:7:8:",
                         ":::1",
                         "1::2::",
                         "1::2::3",
                         "1:2:3:4:5:6:7",
                         "12:34:56:78:9a:bc:de:f0:ab",
                         "::1:2:3:4:5:6:7:8",
                         "1:2:3:4:5:6:7:8::",
                         "::ffff:999.1.2.3",
                         "::00000",
                         "::10000",
                         "fe80::1%7",
                         "ff00::1/",
                         "+2::",
                         "[::1]",
                         "::ffff:1.2.3.4:5",
                         "::ffff:1.2.3",
                         "::ffff:01.2.3.4",
                         "::ffff:1.2.3.4.",
                         "::ffff:1.2.3.4::",
                         "1:2:3:4:5:6::1.2.3.4",
                         "1:2:3:4:5:6:7:1.2.3.4"};
    u8 result[16];
    memset(result, 0xa3, 16);
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) {
        CHECK(!ip_parse6(bad[i], result));
        for (unsigned j = 0; j < 16; ++j)
            CHECK(result[j] == 0xa3);
    }
    // Cover every zero-group mask, both tie positions, and alternating runs.
    u32 seed = 23;
    for (unsigned trial = 0; trial < 65536; ++trial) {
        char text[IpTextSize + 1];
        memset(text, 0x7b, sizeof text);
        u8 value[16];
        for (unsigned i = 0; i < 16; ++i) {
            seed = seed * 1664525u + 1013904223u;
            value[i] = (trial & (1u << (i / 2))) ? (seed >> 24) : 0;
        }
        ip_format6(text, value);
        CHECK(text[IpTextSize] == 0x7b);
        unsigned n = 0;
        while (n < IpTextSize && text[n])
            ++n;
        CHECK(n <= 39 && ip_parse6(text, result));
        for (unsigned i = 0; i < 16; ++i)
            CHECK(value[i] == result[i]);
    }
}
static PipeStore queued;
static void overlap_checks(void) {
    // No active operation for the first two channels. Progress of an
    // application in the last channel must not require a request there.
    loopback = &west;
    pipe_store = &queued;
    unsigned host = Clients - 1, other = 0;
    Message open = {.op = NetSocket, .a = 2, .b = 2, .c = 17, .view = 1};
    Message m = open;
    CHECK(!net_execute(host, &m));
    u64 socket = m.value;
    m = (Message){.op = NetBind, .value = socket, .b = 42070, .view = NetLocalAddress};
    CHECK(!net_execute(host, &m));
    Message read = {
        .op = QueueNetRead, .value = socket, .a = 1, .b = 2, .c = DiskWithContext, .n = 3};
    m = read;
    CHECK(pending_request(other, &m) == NetNotSocket);
    m = (Message){.op = CreatePort, .port_file = socket};
    CHECK(port_request(other, &m) == 6);
    m = read;
    m.value |= 1ul << 32;
    CHECK(pending_request(host, &m) == NetNotSocket);
    m = read;
    m.n = FileBytes + 1;
    CHECK(pending_request(host, &m) == 87);
    m = read;
    m.c |= NetOversize;
    CHECK(pending_request(host, &m) == NetInvalid);
    m = read;
    m.c |= 1u << NetPortShift;
    CHECK(pending_request(host, &m) == NetInvalid);
    m = read;
    m.completion_event = 0x1234;
    CHECK(pending_request(host, &m) == 6);
    m = read;
    CHECK(pending_request(host, &m) == 997);
    m = read;
    CHECK(pending_request(host, &m) == 87);
    Message cancel = {.op = CancelRequests, .value = socket, .a = 2, .b = 2, .c = 1};
    m = cancel;
    CHECK(pending_request(other, &m) == 6);
    m = cancel;
    m.c = 0;
    m.b = 3;
    CHECK(!pending_request(host, &m));
    CHECK(!pipe_notice(host) && queued.active[host] == 2);
    u64 peer = open_dgram(other);
    m = (Message){
        .op = NetSend, .value = peer, .view = NetLocalAddress, .b = 42070, .n = 2, .data = "hi"};
    CHECK(!net_execute(other, &m));
    advance_requests();
    CHECK(pipe_notice(host) == 2 && !pipe_notice(other));
    Message collect = {.op = CollectRequest, .a = 1};
    m = collect;
    CHECK(pending_request(other, &m) == 87);
    m = collect;
    CHECK(!pending_request(host, &m) && m.n == 2 && m.a == 2 && !m.b && m.view >= 49152 &&
          m.data[0] == 'h' && m.data[1] == 'i');
    m = collect;
    CHECK(pending_request(host, &m) == 87);
    m = read;
    CHECK(pending_request(host, &m) == 997);
    net_release(host);
    CHECK(pipe_notice(host) == 2);
    m = collect;
    CHECK(!pending_request(host, &m) && m.b == 0xc0000120u && !m.n && !m.a);
    net_release(other);
    pipe_store = 0;
}
static void event_checks(void) {
    loopback = &west;
    u64 fd = open_dgram(0), peer = open_dgram(1);
    Message m = {.op = NetBind, .value = fd, .b = 45621, .view = NetLocalAddress};
    CHECK(!net_execute(0, &m));
    m = (Message){.op = OpenEvent, .a = 1};
    object_request(0, &m);
    Handle *handle = lookup(0, m.value);
    CHECK(handle && handle->sync && handle->sync->refs == 1);
    SyncObject *original = handle->sync;
    u64 first = m.value;
    Message select = {.op = NetSelectEvent, .value = fd, .b = first, .a = NetFdRead};
    rejected(1, select, NetNotSocket);
    m = select;
    m.value = peer;
    rejected(1, m, 6);
    unsigned rights = handle->rights;
    handle->rights &= ~CanChange;
    rejected(0, select, 5);
    handle->rights = rights;
    m = select;
    CHECK(!net_execute(0, &m) && original->refs == 2 && loopback->subscriptions == 1);
    m = (Message){.op = NetCloseEvent, .value = first};
    object_request(0, &m);
    CHECK(m.value && original->refs == 1 && !lookup(0, first));
    m = (Message){.op = OpenEvent, .a = 1};
    object_request(0, &m);
    u64 second = m.value;
    CHECK(first != second && lookup(0, second) && lookup(0, second)->sync != original);
    Message send = {.op = NetSend, .value = peer, .view = NetLocalAddress, .b = 45621, .n = 0};
    m = send;
    CHECK(!net_execute(1, &m) && original->signaled && !lookup(0, second)->sync->signaled);
    Message info = {.op = NetEnumEvents, .value = fd, .b = first};
    rejected(0, info, 6);
    info.b = second;
    rejected(0, info, NetInvalid);
    info.b = 0;
    rejected(1, info, NetNotSocket);
    m = info;
    CHECK(!net_execute(0, &m) && m.a == NetFdRead && original->signaled);
    select.b = second;
    m = select;
    CHECK(!net_execute(0, &m) && !original->refs && lookup(0, second)->sync->signaled);
    net_release(0);
    net_release(1);
    CHECK(!loopback->subscriptions && lookup(0, second)->sync->refs == 1);
    m = (Message){.op = NetCloseEvent, .value = second};
    object_request(0, &m);
    CHECK(m.value && !lookup(0, second));
}
void boot(void) {
    numeric_test();
    ipv6_test();
    dns_test();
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
    CHECK(east.rx_bytes == 3 && east.tx_packets == 1);
    u64 west_bytes = west.rx_bytes;
    // Same numeric handles, IP and port in another session cannot see the data.
    loopback = &west;
    CHECK(open_dgram(0) == first && west.rx_bytes == west_bytes);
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
    net_totals(&m);
    CHECK(m.n == 32 && !m.value && decode(m.data, 8) == 3 * (NetPackets + 1) &&
          decode(m.data + 8, 8) == NetPackets + 1 &&
          decode(m.data + 16, 8) == 3 * (NetPackets + 3) &&
          decode(m.data + 24, 8) == NetPackets + 3 && west.rx_bytes == west_bytes);
    net_udp_state(&m);
    CHECK(!m.value && m.n == UdpStateBytes && decode(m.data, 8) == NetPackets + 1 &&
          decode(m.data + 8, 8) == NetPackets + 3 && !decode(m.data + 16, 4) &&
          decode(m.data + 20, 4) == 2);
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
    streams_test();
    overlap_checks();
    event_checks();
    quit(0);
}
