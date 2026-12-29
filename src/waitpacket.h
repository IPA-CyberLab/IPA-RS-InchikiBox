// Unnamed wait-completion associations are private to the port owner.
// One reference per handle. While armed, hold the target and reserve one
// queue slot. After signalling, the association ends only on pickup/removal.
#include "ntstatus.h"
enum {
    WaitPacketSlots = 16,
    WaitPacketBytes = 40,
    PacketValid = 0x1f0001,
    PacketAll = 0xf0001,
    PacketGenericAccess = 0x20001,
    PacketMaximum = 0x02000000,
    PacketGenericAll = 0x10000000,
    PacketCancelled = 0xc0000120u,
    PacketPending = 0x103,
    PacketBusy = 0xc00000efu
};
typedef struct WaitPacket {
    unsigned refs;
    SyncObject *target;
    struct WaitPacket *next;
    IoPort *port;
    PortEntry entry;
} WaitPacket;
static WaitPacket wait_packets[Clients][WaitPacketSlots];

static void detach_wait_target(WaitPacket *w, WaitPacket **link) {
    *link = w->next;
    SyncObject *o = w->target;
    w->target = 0;
    w->next = 0;
    --w->port->reserved;
    if (!--o->refs && o->kind == OpenTimer)
        disarm_waitable(o);
}
static void queue_wait_packets(SyncObject *o) {
    while (o->waiting && o->signaled) {
        WaitPacket *w = o->waiting;
        IoPort *p = w->port;
        if (!o->manual)
            --o->signaled;
        unsigned tail = (p->head + p->count) % PortPackets;
        detach_wait_target(w, &o->waiting);
        push_packet(p, w->entry);
        p->origin[tail] = 1 + (w - wait_packets[p->owner]);
    }
}
static void picked_wait_packet(IoPort *p, unsigned slot) {
    WaitPacket *w = &wait_packets[p->owner][slot];
    w->port = 0;
    release_port(p);
}
static u32 cancel_wait_packet(WaitPacket *w, int remove) {
    IoPort *p = w->port;
    if (!p)
        return PacketCancelled;
    if (w->target) {
        WaitPacket **link = &w->target->waiting;
        while (*link && *link != w)
            link = &(*link)->next;
        if (!*link)
            return NtInternalError;
        detach_wait_target(w, link);
    } else {
        if (!remove)
            return PacketPending;
        // Compact just the matching ring entry. A posted packet with
        // identical key, context and data is not the target of cancellation.
        unsigned tag = 1 + (w - wait_packets[p->owner]);
        unsigned i = 0;
        while (i < p->count && p->origin[(p->head + i) % PortPackets] != tag)
            i++;
        if (i == p->count)
            return NtInternalError;
        for (++i; i < p->count; i++) {
            unsigned from = (p->head + i) % PortPackets;
            unsigned to = (p->head + i - 1) % PortPackets;
            p->queue[to] = p->queue[from];
            p->origin[to] = p->origin[from];
        }
        p->count--;
    }
    w->port = 0;
    release_port(p);
    return 0;
}
static void packet_wait_limit(unsigned owner, unsigned thread, u64 *limit) {
    const IoPort *port = port_waits[owner][thread].port;
    for (unsigned i = 0; i < WaitPacketSlots; i++) {
        const WaitPacket *w = &wait_packets[owner][i];
        const SyncObject *o = w->target;
        if (o && w->port == port && o->kind == OpenTimer && o->due && o->due < *limit)
            *limit = o->due;
    }
}
static u32 wait_packet_request(unsigned owner, Message *m) {
    u64 handle = m->value;
    m->value = 0;
    if (m->inherit || m->b || m->c || m->n != (m->op == BindWaitPacket ? WaitPacketBytes : 0))
        return NtBadParameter;
    if (m->op == NewWaitPacket) {
        if (handle)
            return NtBadParameter;
        // Only for a fresh unnamed packet in the caller's own table.
        // SYNCHRONIZE survives an explicit request but is not implied
        // by GENERIC_ALL. Do not grant security or reserved access bits.
        if (m->a & 0x0de00000u)
            return NtUnsupported;
        u32 rights = m->a & PacketValid;
        if (m->a & (PacketGenericAll | PacketMaximum))
            rights |= PacketAll;
        if (m->a & 0xe0000000u)
            rights |= PacketGenericAccess;
        unsigned index = free_slot(owner, OpenCount);
        if (index == OpenCount)
            return NtTooManyHandles;
        for (unsigned i = 0; i < WaitPacketSlots; i++) {
            WaitPacket *w = &wait_packets[owner][i];
            if (!w->refs) {
                *w = (WaitPacket){.refs = 1};
                handles[owner][index] = (Handle){.packet = w, .rights = rights};
                m->value = issue_handle(owner, index);
                return 0;
            }
        }
        return NtInsufficientResources;
    }
    Handle *h = lookup(owner, handle);
    if (!h)
        return NtBadHandle;
    WaitPacket *w = h->packet;
    if (m->op == QueryWaitPacket) {
        if (m->a)
            return NtBadParameter;
        if (!w)
            return NtUnsupported;
        m->value = h->rights;
        m->a = w->refs;
        // Include this transient query and a retained association.
        m->b = w->refs + 1 + !!w->port;
        m->inherit = !!(h->flags & ProtectClose);
        return 0;
    }
    if (!w)
        return NtBadHandle;
    if (!(h->rights & 1))
        return NtAccessDenied;
    if (m->op == CancelWaitPacket)
        return m->a <= 1 ? cancel_wait_packet(w, m->a) : NtBadParameter;
    if (m->op != BindWaitPacket)
        return NtBadParameter;
    if (w->port)
        return PacketBusy;
    Handle *completion = lookup(owner, decode(m->data, 8));
    Handle *target = lookup(owner, decode(m->data + 8, 8));
    if (!completion || !completion->port || !target)
        return NtBadHandle;
    SyncObject *o = target->sync;
    if (!o || (o->kind != OpenEvent && o->kind != OpenSemaphore && o->kind != OpenTimer))
        return NtUnsupported;
    if (!(target->rights & CanWait))
        return NtAccessDenied;
    IoPort *p = completion->port;
    if (p->count + p->reserved >= PortPackets)
        return NtInsufficientResources;
    // The current Win32 dequeue interface has a DWORD byte count.
    u64 info = decode(m->data + 32, 8);
    if (info > 0xffffffffu)
        return NtUnsupported;
    w->entry = (PortEntry){decode(m->data + 16, 8), decode(m->data + 24, 8), m->a, (u32)info, 0, 0};
    w->target = o;
    ++o->refs;
    w->port = p;
    ++p->refs;
    ++p->reserved;
    WaitPacket **link = &o->waiting;
    while (*link)
        link = &(*link)->next;
    *link = w;
    m->value = !!o->signaled;
    if (o->signaled)
        queue_wait_packets(o);
    return 0;
}
