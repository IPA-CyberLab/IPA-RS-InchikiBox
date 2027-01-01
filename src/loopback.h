// Virtual interfaces exist only in this session's broker, after fork.
// No guest address or handle is ever passed to Linux socket APIs.
enum {
    NetTotalBytes = 32,
    NetSlots = 32,
    UdpCounterBytes = 24,
    UdpLoopback = 1,
    UdpPidMask = 0xfc,
    UdpTableOffset = 2 * UdpCounterBytes,
    UdpStateBytes = UdpTableOffset + 4 * NetSlots,
    NetPackets = 8,
    NetOversize = 0x80000000u,
    NetLocalAddress = 0x7f000001u,
    NetBase = 0x31000000u,
    NetLimit = 0x32000000u,
    NetV6Base = 0x31800000u,
    NetInet = 2,
    NetInet6 = 23,
    NetInvalid = 10022,
    NetFault = 10014,
    NetDenied = 10013,
    NetWouldBlock = 10035,
    NetNotSocket = 10038,
    NetMissingPeer = 10039,
    NetTooBig = 10040,
    NetProtocol = 10043,
    NetUnsupported = 10045,
    NetFamily = 10047,
    NetAddressInUse = 10048,
    NetNoBuffers = 10055,
    NetReset = 10054,
    NetConnected = 10056,
    NetNotConnected = 10057,
    NetShutdownError = 10058,
    NetRefused = 10061,
    NetUninitialized = 10093,
    NetReadSize = 0x4004667fu,
    NetNonblock = 0x8004667eu
};
#define NET_WAIT_BASE 0xfffffffff5000000ul
typedef struct {
    u16 source, length;
} NetPacket;
typedef struct NetEndpoint NetEndpoint;
struct NetEndpoint {
    u32 id, owner, nonblocking;
    FileCursor io; // completion state only, never a disk or pipe handle
    // All links stay within this fixed broker table. A pending child is
    // private to its listener until accept returns it to the application.
    SyncObject *signal;
    u32 enabled, armed, record, connect_error, close_error;
    unsigned stream, child, hidden, backlog, connected, reset, stopped;
    NetEndpoint *peer, *queue[NetPackets];
    u16 port, remote;
    u32 local;
    unsigned count, used, capacity, exclusive;
    NetPacket packet[NetPackets];
    u8 bytes[FileBytes];
};
typedef struct {
    u64 id;
    u32 op;
} NetWait;
// Cache indices are also used by the private network service protocol.
enum { DnsLocal, DnsStation, DnsPtr, DnsLocal6, DnsStation6, DnsPtr6, DnsKeys };
typedef struct {
    u64 until[DnsKeys];
} DnsCache;
typedef struct {
    DnsCache dns;
    struct {
        u64 input, output;
        u32 no_port, errors;
    } udp[2];
    u64 tx_bytes, tx_packets, rx_bytes, rx_packets;
    NetEndpoint endpoints[NetSlots];
    u32 next[2], ephemeral, subscriptions;
    NetWait waiting[Clients][ThreadLimit];
} NetStore;
static NetStore *loopback;
// Disjoint, non-recycled socket ranges let the worker validate the
// correct output size before a consuming call. The broker still checks
// the complete identifier and owner, including hidden accepted sockets.
static unsigned net_family(u64 id) {
    return id >= NetV6Base && id < NetLimit ? NetInet6 : NetInet;
}
static NetEndpoint *net_lookup(unsigned owner, u64 id) {
    if (!id || !loopback || owner >= Clients)
        return 0;
    for (unsigned i = 0; i < NetSlots; i++) {
        NetEndpoint *e = loopback->endpoints + i;
        if (e->id == id && e->owner == owner && !e->hidden)
            return e;
    }
    return 0;
}
static int net_number(u64 id) {
    return id >= NetBase && id < NetLimit && !(id & 3);
}
static int net_queued(u32 op) {
    return op == QueueNetRead || op == QueueNetWrite;
}
static FileCursor *net_cursor(unsigned owner, u64 id) {
    NetEndpoint *e = net_lookup(owner, id);
    return e ? &e->io : 0;
}
static NetEndpoint *net_bound(u32 port, const NetEndpoint *sender) {
    for (unsigned i = 0; i < NetSlots; i++) {
        NetEndpoint *e = loopback->endpoints + i;
        if (e->id && !e->child && e->port == port && e->stream == sender->stream &&
            net_family(e->id) == net_family(sender->id))
            return e;
    }
    return 0;
}
#include "netevents.h"
static void net_close(NetEndpoint *e) {
    net_unselect(e);
    if (e->backlog)
        while (e->count) {
            NetEndpoint *queued = e->queue[--e->count];
            if (queued->peer)
                queued->peer->reset = 1;
            net_close(queued);
        }
    if (e->peer) {
        if (e->used)
            e->peer->reset = 1;
        e->peer->peer = 0;
    }
    if (e->io.overlapped && pipe_store)
        cancel_endpoint(&e->io);
    if (e->io.port)
        release_port(e->io.port);
    memset(e, 0, sizeof *e);
}
static void net_release(unsigned owner) {
    for (unsigned i = 0; i < NetSlots; i++) {
        NetEndpoint *e = loopback->endpoints + i;
        if (e->id && e->owner == owner && !e->hidden)
            net_close(e);
    }
    net_scan();
}
static void net_autobind(NetEndpoint *e) {
    // More candidate ports than slots, so at most NetSlots probes.
    do {
        u32 port = 49152 + (loopback->ephemeral++ & 16383);
        if (!net_bound(port, e)) {
            e->port = port;
            break;
        }
    } while (1);
}
#include "netoptions.h"
// Count committed broker deliveries only. A retry or peek is not a
// second delivery. Zero-length UDP datagrams are still packets.
static void net_count(u32 bytes, int delivered) {
    loopback->tx_bytes += bytes;
    ++loopback->tx_packets;
    if (delivered) {
        loopback->rx_bytes += bytes;
        ++loopback->rx_packets;
    }
}
static void net_totals(Message *m) {
    encode(m->data, 8, loopback->rx_bytes);
    encode(m->data + 8, 8, loopback->rx_packets);
    encode(m->data + 16, 8, loopback->tx_bytes);
    encode(m->data + 24, 8, loopback->tx_packets);
    m->n = NetTotalBytes;
    m->value = 0;
}
// Only a session-local Windows PID can be returned. The low bit stays
// available for the address class because guest_pid is a multiple of four.
// Never use channel PIDs, endpoint identifiers or a supplied owner.
static void net_udp_state(Message *m) {
    _Static_assert(4 * Clients <= UdpPidMask, "room for guest PID");
    memset(m->data, 0, UdpStateBytes);
    for (unsigned i = 0; i < 2; ++i) {
        u8 *p = m->data + i * UdpCounterBytes;
        encode(p, 8, loopback->udp[i].input);
        encode(p + 8, 8, loopback->udp[i].output);
        encode(p + 16, 4, loopback->udp[i].no_port);
        encode(p + 20, 4, loopback->udp[i].errors);
    }
    u8 *row = m->data + UdpTableOffset;
    for (unsigned i = 0; i < NetSlots; ++i) {
        const NetEndpoint *e = &loopback->endpoints[i];
        if (!e->id || e->stream || !e->port)
            continue;
        encode(row, 2, e->port);
        row[2] = net_family(e->id);
        row[3] = e->remote || e->local ? UdpLoopback : 0;
        if (m->a == 1 && e->owner < Clients)
            row[3] |= guest_pid(e->owner);
        row += 4;
    }
    m->n = UdpStateBytes;
    m->value = 0;
}
#include "netstream.h"
static u32 net_send(NetEndpoint *e, Message *m, u32 n) {
    if (m->a)
        return NetUnsupported;
    u32 target = m->b;
    if (m->view || target) {
        if (m->view != NetLocalAddress)
            return NetDenied;
        if (!target || target > 65535)
            return NetInvalid;
    } else {
        target = e->remote;
        if (!target)
            return NetMissingPeer;
    }
    if (!e->port)
        net_autobind(e);
    NetEndpoint *dst = net_bound(target, e);
    // Local UDP is best effort. An unbound port, a disallowed source or
    // a full receive queue drops the datagram, including zero-byte ones.
    int delivered = dst && (!dst->remote || dst->remote == e->port) && dst->count < NetPackets &&
                    n <= dst->capacity - dst->used;
    net_count(n, delivered);
    unsigned family = net_family(e->id) == NetInet6;
    ++loopback->udp[family].output;
    if (!dst)
        ++loopback->udp[family].no_port;
    else if (!delivered)
        ++loopback->udp[family].errors;
    if (delivered) {
        ++loopback->udp[family].input;
        memcpy(dst->bytes + dst->used, m->data, n);
        dst->used += n;
        dst->packet[dst->count++] = (NetPacket){e->port, n};
    }
    m->value = n;
    return 0;
}
static u32 net_receive(NetEndpoint *e, Message *m, u32 n) {
    if (m->c >= ThreadLimit || !e->port)
        return NetInvalid;
    if (m->a & ~2u)
        return NetUnsupported;
    if (!e->count) {
        return net_defer(e, m);
    }
    NetPacket p = e->packet[0];
    m->b = p.source;
    m->view = NetLocalAddress;
    m->value = m->n = p.length > n ? n : p.length;
    memcpy(m->data, e->bytes, m->n);
    if (!(m->a & 2)) {
        e->used -= p.length;
        memmove(e->bytes, e->bytes + p.length, e->used);
        e->count--;
        memmove(e->packet, e->packet + 1, e->count * sizeof p);
    }
    return p.length > n ? NetTooBig : 0;
}
static u32 net_perform(unsigned owner, Message *m) {
    u32 n = m->n;
    m->n = 0;
    if (n > FileBytes || (n && m->op != NetSend && m->op != NetReceive))
        return NetInvalid;
    if (m->op == NetSocket)
        return net_open(owner, m);
    if (m->op == NetCleanup) {
        net_release(owner);
        m->value = 0;
        return 0;
    }
    NetEndpoint *e = net_lookup(owner, m->value);
    if (!e)
        return NetNotSocket;
    m->value = 0;
    switch (m->op) {
    case NetBind:
        if (e->port || m->b > 65535)
            return NetInvalid;
        if (m->view && m->view != NetLocalAddress)
            return NetDenied;
        if (m->b) {
            NetEndpoint *previous = net_bound(m->b, e);
            if (previous)
                return previous->exclusive ? NetDenied : NetAddressInUse;
        }
        e->local = m->view;
        if (m->b)
            e->port = m->b;
        else
            net_autobind(e);
        return 0;
    case NetListen:
        return net_listen(e, m);
    case NetAccept:
        return net_accept(e, m);
    case NetShutdown:
        return net_shutdown(e, m);
    case NetConnect:
        if (m->view != NetLocalAddress)
            return NetDenied;
        if (!m->b || m->b > 65535)
            return NetInvalid;
        if (e->stream)
            return stream_connect(e, m->b);
        if (!e->port)
            net_autobind(e);
        if (e->remote != m->b)
            e->used = e->count = 0;
        e->remote = m->b;
        return 0;
    case NetLocal:
        if (!e->port)
            return NetInvalid;
        m->view = e->remote ? NetLocalAddress : e->local;
        m->b = e->port;
        return 0;
    case NetPeer:
        if (!e->remote)
            return NetNotConnected;
        m->view = NetLocalAddress;
        m->b = e->remote;
        return 0;
    case NetGetOption:
    case NetSetOption:
        return net_option(e, m);
    case NetSelectEvent:
    case NetEnumEvents:
        return net_events(e, m);
    case NetIoctl:
        if (m->a == NetNonblock && e->signal && !m->b)
            return NetInvalid;
        if (m->a == NetNonblock)
            e->nonblocking = !!m->b;
        else if (m->a == NetReadSize)
            m->b = e->used;
        else
            return NetUnsupported;
        return 0;
    case NetSend:
        if (m->c & NetOversize) {
            if (!e->stream)
                return NetTooBig;
            m->c &= ~NetOversize;
        }
        if (m->c >= ThreadLimit)
            return NetInvalid;
        if (e->stopped & 2)
            return NetShutdownError;
        return e->stream ? stream_send(e, m, n) : net_send(e, m, n);
    case NetReceive:
        if (m->c >= ThreadLimit)
            return NetInvalid;
        if (e->stopped & 1)
            return NetShutdownError;
        return e->stream ? stream_receive(e, m, n) : net_receive(e, m, n);
    case NetClose:
        net_close(e);
        return 0;
    default:
        return NetUnsupported;
    }
}
static u32 net_execute(unsigned owner, Message *m) {
    u64 socket = m->value;
    u32 status = net_perform(owner, m);
    if (loopback->subscriptions) {
        NetEndpoint *e = net_lookup(owner, socket);
        if (e && e->signal) {
            if (m->op == NetReceive)
                e->armed |= e->enabled & NetFdRead;
            if (m->op == NetAccept)
                e->armed |= e->enabled & NetFdAccept;
            if (m->op == NetSend && status == NetWouldBlock)
                e->armed |= e->enabled & NetFdWrite;
            if (m->op == NetConnect && (!status || status == NetRefused)) {
                e->armed |= e->enabled & NetFdConnect;
                net_notice(e, NetFdConnect, status);
            }
        }
        net_scan();
    }
    return status;
}
static void net_request(unsigned owner, Message *m) {
    u32 code = net_execute(owner, m);
    if (code) {
        m->error = code;
        m->value = ~0ul;
        m->c = 0;
    }
}
