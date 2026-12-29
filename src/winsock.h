// User-mode Winsock 2.x. All guest fields have Windows LLP64 sizes even
// on hosts where long is 64 bits. Only IP and port use network byte order.
static unsigned wsa_users;
static u64 wsa_failure(u32 code) {
    last_error = code;
    return ~0ul;
}
static u64 wsa_start(unsigned requested, u64 out) {
    unsigned major = requested & 255, minor = requested >> 8 & 255;
    if (major < 2)
        return 10092;
    if (!out)
        return NetFault;
    if (wsa_users == 0xffffffffu)
        return 10067;
    u8 *d = access_at(out, 408, W);
    memset(d, 0, 408);
    encode(d, 2, major > 2 || minor > 2 ? 0x202 : 2 | minor << 8);
    encode(d + 2, 2, 0x202);
    // iMaxSockets, iMaxUdpDg and lpVendorInfo are unused by Winsock 2.
    const char label[] = "InchikiBox Winsock 2.2";
    const char status[] = "Running";
    memcpy(d + 16, label, sizeof label);
    memcpy(d + 273, status, sizeof status);
    wsa_users++;
    return 0;
}
// The broker accepts only two address states per family, wildcard and
// local. NetLocalAddress is their existing wire tag for the latter.
// No scope, partial match, mapped IPv4 or non-loopback address is routed.
static u32 net_address(Message *m, u64 ptr, int bytes) {
    if (!ptr || bytes < 16)
        return NetFault;
    const u8 *p = access_at(ptr, 16, R);
    unsigned family = net_family(m->value);
    if (decode(p, 2) != family)
        return NetFamily;
    if (family == NetInet6) {
        if (bytes < 28)
            return NetFault;
        p = access_at(ptr, 28, R);
        if (decode(p + 4, 4))
            return NetUnsupported;
        if (decode(p + 24, 4) || decode(p + 8, 8) || decode(p + 16, 7) || p[23] > 1)
            return NetDenied;
        m->view = p[23] ? NetLocalAddress : 0;
    } else {
        m->view = __builtin_bswap32(decode(p + 4, 4));
    }
    m->b = __builtin_bswap16(decode(p + 2, 2));
    return 0;
}
static int net_can_write(u64 socket, u64 ptr, u64 length) {
    int bytes = net_family(socket) == NetInet6 ? 28 : 16;
    if (!ptr || !length || (int)load(length, 4) < bytes)
        return 0;
    access_at(ptr, bytes, W);
    access_at(length, 4, W);
    return 1;
}
static void net_sockaddr(const Message *m, u64 socket, u64 ptr, u64 length) {
    unsigned family = net_family(socket);
    unsigned bytes = family == NetInet6 ? 28 : 16;
    u8 *p = access_at(ptr, bytes, W);
    memset(p, 0, bytes);
    encode(p, 2, family);
    encode(p + 2, 2, __builtin_bswap16(m->b));
    if (family == NetInet6)
        p[23] = m->view == NetLocalAddress;
    else
        encode(p + 4, 4, __builtin_bswap32(m->view));
    save(length, 4, bytes);
}
static u64 wsa_blocking(Message *m) {
    u64 result = rpc(m);
    if (m->c == ~0u) {
        if (nesting || in_callback)
            fail("blocking socket in callback", m->op);
        return block_until(NET_WAIT_BASE + running, 0, 0xffffffffu);
    }
    return result;
}
static u64 wsa_send(unsigned id, const u64 *a) {
    if ((int)a[2] < 0 || ((u32)a[2] && !a[1]))
        return wsa_failure(NetFault);
    Message m = {.op = NetSend, .value = a[0], .n = a[2], .a = a[3], .c = running};
    if (m.n > FileBytes) {
        m.n = FileBytes;
        m.c |= NetOversize;
    }
    if (id == Apisendto && a[4]) {
        u32 code = net_address(&m, a[4], a[5]);
        if (code)
            return wsa_failure(code);
        if (!m.b && !m.view)
            return wsa_failure(NetInvalid);
    }
    if (m.n)
        memcpy(m.data, access_at(a[1], m.n, R), m.n);
    return wsa_blocking(&m);
}
static u64 wsa_receive(unsigned id, const u64 *a) {
    int source = id == Apirecvfrom && a[4];
    if ((int)a[2] < 0 || ((u32)a[2] && !a[1]) || (source && !net_can_write(a[0], a[4], a[5])))
        return wsa_failure(NetFault);
    Message m = {.op = NetReceive, .value = a[0], .a = a[3], .c = running};
    m.n = (u32)a[2] > FileBytes ? FileBytes : (u32)a[2];
    if (m.n)
        access_at(a[1], m.n, W);
    u64 result = wsa_blocking(&m);
    if (m.c == ~0u)
        return result;
    if (result != ~0ul || last_error == NetTooBig) {
        if (m.n)
            memcpy(access_at(a[1], m.n, W), m.data, m.n);
        if (source)
            net_sockaddr(&m, a[0], a[4], a[5]);
    }
    return result;
}
#include "netspans.h"
#include "dnsapi.h"
#include "wsnames.h"
static u64 winsock_api(unsigned id, const u64 *a) {
    if (id >= Apigethostname && id <= ApiInetNtopW)
        return wsa_name_api(id, a);
    switch (id) {
    case ApiWSAGetLastError:
        return last_error;
    case ApiWSASetLastError:
        last_error = a[0];
        return 0;
    case ApiWSAStartup:
        return wsa_start(a[0], a[1]);
    case Apihtons:
    case Apintohs:
        return __builtin_bswap16(a[0]);
    case Apihtonl:
    case Apintohl:
        return __builtin_bswap32(a[0]);
    }
    if (!wsa_users) {
        if ((id >= ApiWSACreateEvent && id <= ApiWSAResetEvent) || id == ApiWSAGetOverlappedResult)
            return error(NetUninitialized);
        return wsa_failure(NetUninitialized);
    }
    Message m = {.value = a[0]};
    switch (id) {
    case ApiWSACreateEvent: {
        const u64 properties[] = {0, 1, 0, 0};
        return sync_api(ApiCreateEventW, properties);
    }
    case ApiWSACloseEvent:
        m.op = NetCloseEvent;
        return rpc(&m);
    case ApiWSASetEvent:
    case ApiWSAResetEvent:
        return sync_api(id == ApiWSASetEvent ? ApiSetEvent : ApiResetEvent, a);
    case ApiWSAWaitForMultipleEvents:
        if (!(u32)a[0] || (u32)a[0] > WaitLimit || !a[1])
            return wsa_failure(87);
        return wait_objects(ApiWaitForMultipleObjectsEx, a);
    case ApiWSAEventSelect:
    case ApiWSAEnumNetworkEvents: {
        if (a[1] && !object_number(a[1]))
            return wsa_failure(6);
        int query = id == ApiWSAEnumNetworkEvents;
        if (query && !a[2])
            return wsa_failure(NetFault);
        if (query)
            access_at(a[2], 44, W);
        m.op = query ? NetEnumEvents : NetSelectEvent;
        m.a = query ? 0 : (u32)a[2];
        m.b = a[1];
        u64 result = rpc(&m);
        if (!result && query) {
            u8 *p = access_at(a[2], 44, W);
            memset(p, 0, 44);
            encode(p, 4, m.a);
            encode(p + 20, 4, m.b);
            encode(p + 24, 4, m.c);
        }
        return result;
    }
    case ApiWSACleanup:
        if (--wsa_users)
            return 0;
        m.op = NetCleanup;
        return rpc(&m);
    case ApiWSAGetOverlappedResult:
        return socket_result(a);
    case ApiWSASend:
    case ApiWSASendTo:
    case ApiWSARecv:
    case ApiWSARecvFrom:
        return wsa_vector(id, a);
    case ApiWSASocketW:
    case ApiWSASocketA:
        // Broker ownership excludes inheritance even on the default path.
        if (a[3] || (u32)a[4] || ((u32)a[5] & ~0x81u))
            return wsa_failure(NetUnsupported);
        __attribute__((fallthrough));
    case Apisocket:
        m.op = NetSocket;
        m.view = id == Apisocket || (a[5] & 1);
        m.a = a[0];
        m.b = a[1];
        m.c = a[2];
        return rpc(&m);
    case Apibind:
    case Apiconnect: {
        m.op = id == Apibind ? NetBind : NetConnect;
        u32 code = net_address(&m, a[1], a[2]);
        return code ? wsa_failure(code) : rpc(&m);
    }
    case Apilisten:
    case Apishutdown:
        m.op = id == Apilisten ? NetListen : NetShutdown;
        m.a = a[1];
        return rpc(&m);
    case Apiaccept: {
        if (a[1] && !net_can_write(a[0], a[1], a[2]))
            return wsa_failure(NetFault);
        m.op = NetAccept;
        m.c = running;
        u64 result = wsa_blocking(&m);
        if (result != ~0ul && m.c != ~0u && a[1])
            net_sockaddr(&m, a[0], a[1], a[2]);
        return result;
    }
    case Apigetsockname:
    case Apigetpeername: {
        if (!net_can_write(a[0], a[1], a[2]))
            return wsa_failure(NetFault);
        m.op = id == Apigetsockname ? NetLocal : NetPeer;
        u64 result = rpc(&m);
        if (!result)
            net_sockaddr(&m, a[0], a[1], a[2]);
        return result;
    }
    case Apigetsockopt:
    case Apisetsockopt: {
        int set = id == Apisetsockopt;
        if (!a[3] || !a[4] || (set ? (int)a[4] : (int)load(a[4], 4)) < 4)
            return wsa_failure(NetFault);
        m.op = set ? NetSetOption : NetGetOption;
        m.a = a[1];
        m.b = a[2];
        if (set)
            m.c = load(a[3], 4);
        else {
            access_at(a[3], 4, W);
            access_at(a[4], 4, W);
        }
        u64 result = rpc(&m);
        if (!result && !set) {
            if (m.view != 1 && m.view != 4)
                fail("invalid socket option width", m.view);
            save(a[3], m.view, m.c);
            save(a[4], 4, m.view);
        }
        return result;
    }
    case Apiioctlsocket: {
        if (!a[2])
            return wsa_failure(NetFault);
        m.op = NetIoctl;
        m.a = a[1];
        if (m.a == NetNonblock)
            m.b = load(a[2], 4);
        u64 result = rpc(&m);
        if (!result && m.a == NetReadSize)
            save(a[2], 4, m.b);
        return result;
    }
    case Apisend:
    case Apisendto:
        return wsa_send(id, a);
    case Apirecv:
    case Apirecvfrom:
        return wsa_receive(id, a);
    case Apiclosesocket:
        m.op = NetClose;
        return rpc(&m);
    default:
        fail("Winsock operation", id);
    }
}
