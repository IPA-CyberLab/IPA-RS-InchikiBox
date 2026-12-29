// WSAEventSelect keeps one record per socket. Consuming the record and
// resetting its event is one broker operation. A read, accept or a blocked
// send re-enables its corresponding notification independently of the event.
enum {
    NetFdRead = 1,
    NetFdWrite = 2,
    NetFdAccept = 8,
    NetFdConnect = 16,
    NetFdClose = 32,
    NetFdSupported = NetFdRead | NetFdWrite | NetFdAccept | NetFdConnect | NetFdClose
};
static void net_unselect(NetEndpoint *e) {
    if (e->signal) {
        --e->signal->refs;
        --loopback->subscriptions;
    }
    e->signal = 0;
    e->enabled = e->armed = e->record = e->connect_error = e->close_error = 0;
}
static void net_subscribe(NetEndpoint *e, SyncObject *event, u32 mask) {
    net_unselect(e);
    e->nonblocking = 1;
    if (mask) {
        e->enabled = e->armed = mask;
        e->signal = event;
        ++event->refs;
        ++loopback->subscriptions;
    }
}
static void net_notice(NetEndpoint *e, u32 mask, u32 code) {
    u32 fired = mask & e->armed;
    if (!fired)
        return;
    e->armed &= ~fired;
    e->record |= fired;
    if (fired & NetFdConnect)
        e->connect_error = code;
    if (fired & NetFdClose)
        e->close_error = code;
    signal_wait_target(e->signal);
}
static void net_scan(void) {
    if (!loopback->subscriptions)
        return;
    for (unsigned j = 0; j < NetSlots; ++j) {
        NetEndpoint *e = &loopback->endpoints[j];
        if (!e->armed)
            continue;
        if (e->backlog) {
            if (e->count)
                net_notice(e, NetFdAccept, 0);
            continue;
        }
        if (e->stream && !e->connected)
            continue;
        if (!(e->stopped & 1) && (e->stream ? e->used : e->count) && !e->reset)
            net_notice(e, NetFdRead, 0);
        if (e->stream && (e->reset || (!e->used && (!e->peer || (e->peer->stopped & 2)))))
            net_notice(e, NetFdClose, e->reset ? NetReset : 0);
        if (!(e->stopped & 2) && !e->reset &&
            (!e->stream ||
             (e->peer && !(e->peer->stopped & 1) && e->peer->used < e->peer->capacity)))
            net_notice(e, NetFdWrite, 0);
    }
}
static u32 net_events(NetEndpoint *e, Message *m) {
    SyncObject *event = 0;
    if (m->b) {
        Handle *h = lookup(e->owner, m->b);
        if (!h || !h->sync || h->sync->kind != OpenEvent)
            return 6;
        if (!(h->rights & CanChange))
            return 5;
        event = h->sync;
    }
    if (m->op == NetSelectEvent) {
        if (m->a & ~NetFdSupported)
            return NetUnsupported;
        if (!!event != !!m->a)
            return NetInvalid;
        net_subscribe(e, event, m->a);
    } else {
        if (event && event != e->signal)
            return NetInvalid;
        m->a = e->record;
        m->b = e->connect_error;
        m->c = e->close_error;
        e->record = e->connect_error = e->close_error = 0;
        if (event)
            event->signaled = 0;
    }
    return 0;
}
