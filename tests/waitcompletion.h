// Cancellation must follow the broker's private association, even when
// two guest-provided payloads are byte-for-byte identical.
static Message associate_request(u64 w, u64 p, u64 target, unsigned n) {
    Message m = {.op = BindWaitPacket, .value = w, .n = WaitPacketBytes, .error = 123};
    encode(m.data, 8, p);
    encode(m.data + 8, 8, target);
    encode(m.data + 16, 8, 0x1234567800000000ul + n);
    encode(m.data + 24, 8, 0xabcd987600000000ul + n);
    encode(m.data + 32, 8, n);
    return m;
}
static Message object_reply(Message m) {
    object_request(0, &m);
    return m;
}
static u64 wait_object(unsigned op, unsigned a, unsigned b) {
    Message m = {.op = op, .a = a, .b = b};
    object_request(0, &m);
    CHECK(!m.error && m.value && !m.c);
    return m.value;
}
static void close_wait_object(u64 h) {
    Message m = {.op = CloseObject, .value = h};
    object_request(0, &m);
    CHECK(!m.error && m.value);
}
static u32 cancel_status(u64 h, unsigned remove) {
    return object_reply((Message){.op = CancelWaitPacket, .value = h, .a = remove}).c;
}
static void test_wait_packets(void) {
    u64 port = wait_object(CreatePort, 0, 0);
    u64 event = wait_object(OpenEvent, 0, 0);
    CHECK(object_reply((Message){.op = NewWaitPacket, .a = 0x01000000}).c == NtUnsupported);
    u64 full = wait_object(NewWaitPacket, PacketGenericAll | 0x40, 0);
    Message query = {.op = QueryWaitPacket, .value = full, .error = 125};
    Message info = query;
    object_request(1, &info);
    CHECK(info.c == NtBadHandle && !info.value && !info.a && !info.b);
    info = object_reply(query);
    CHECK(!info.c && info.value == PacketAll && info.a == 1 && info.b == 2 && !info.inherit &&
          info.error == 125);
    CHECK(object_reply((Message){.op = QueryWaitPacket, .value = event}).c == NtUnsupported);
    CHECK(object_reply((Message){.op = QueryWaitPacket, .value = full, .a = 1}).c ==
          NtBadParameter);
    CHECK(object_reply((Message){.op = QueryWaitPacket, .value = full, .n = 1}).c ==
          NtBadParameter);
    CHECK(lookup(0, full)->rights == PacketAll && cancel_status(full, 1) == PacketCancelled);
    CHECK(!object_reply(associate_request(full, port, event, 0)).c && !cancel_status(full, 1));
    close_wait_object(full);
    CHECK(object_reply(query).c == NtBadHandle);
    full = wait_object(NewWaitPacket, PacketMaximum | 0x100000, 0);
    CHECK(lookup(0, full)->rights == PacketValid);
    close_wait_object(full);
    u64 primary = wait_object(NewWaitPacket, 1, 0);
    u64 second = wait_object(NewWaitPacket, 0x1f0001, 0);
    IoPort *p = lookup(0, port)->port;
    SyncObject *o = lookup(0, event)->sync;
    Message bind = associate_request(primary, port, event, 1);
    Message bad = bind;
    object_request(1, &bad);
    CHECK(bad.c == NtBadHandle && !bad.value && !bad.n);
    bad = bind;
    --bad.n;
    CHECK(object_reply(bad).c == NtBadParameter);
    bad = bind;
    encode(bad.data + 32, 8, 1ul << 32);
    CHECK(object_reply(bad).c == NtUnsupported);
    bad = bind;
    encode(bad.data, 8, event);
    CHECK(object_reply(bad).c == NtBadHandle);
    u64 limited = wait_object(NewWaitPacket, 0x40, 0);
    info = object_reply((Message){.op = QueryWaitPacket, .value = limited});
    CHECK(!info.c && !info.value && info.a == 1);
    CHECK(object_reply(associate_request(limited, port, event, 0)).c == NtAccessDenied);
    CHECK(cancel_status(limited, 1) == NtAccessDenied);
    close_wait_object(limited);
    CHECK(cancel_status(limited, 1) == NtBadHandle);
    Message dup = object_reply((Message){.op = CopyHandle, .value = primary, .a = 1});
    CHECK(!dup.value && dup.error == 50);
    dup = object_reply((Message){.op = CopyHandle, .value = primary});
    CHECK(dup.value && lookup(0, primary)->packet->refs == 2);
    CHECK(p->refs == 1 && !p->count && !p->reserved && o->refs == 1 && !o->waiting);
    CHECK(cancel_status(primary, 1) == PacketCancelled);
    Message done = object_reply(bind);
    CHECK(!done.c && !done.value && !done.n && done.error == 123);
    CHECK(p->refs == 2 && p->reserved == 1 && o->refs == 2 && o->waiting);
    query.value = dup.value;
    info = object_reply(query);
    CHECK(!info.c && info.value == 1 && info.a == 2 && info.b == 4);
    CHECK(object_reply(bind).c == PacketBusy);
    close_wait_object(primary);
    CHECK(p->reserved == 1 && cancel_status(dup.value, 0) == 0 && !p->reserved);
    primary = dup.value;
    bind = associate_request(primary, port, event, 1);
    for (unsigned i = 0; i < PortPackets - 1; ++i) {
        CHECK(post_to(port, i).value);
        check_packet(get_from(port, 0, 0, 0), i);
    }
    CHECK(post_to(port, 1).value);
    CHECK(!object_reply(bind).c);
    CHECK(!object_reply(associate_request(second, port, event, 2)).c);
    signal_wait_target(o);
    CHECK(p->count == 2 && p->reserved == 1 && !o->signaled);
    CHECK(cancel_status(primary, 0) == PacketPending);
    signal_wait_target(o);
    CHECK(!p->reserved && p->count == 3 && !o->waiting && !o->signaled);
    CHECK(post_to(port, 3).value);
    CHECK(cancel_status(primary, 1) == 0 && p->count == 3);
    check_packet(get_from(port, 0, 0, 0), 1);
    CHECK(cancel_status(second, 0) == PacketPending);
    check_packet(get_from(port, 0, 0, 0), 2);
    CHECK(cancel_status(second, 0) == PacketCancelled);
    check_packet(get_from(port, 0, 0, 0), 3);
    CHECK(!object_reply(bind).c);
    for (unsigned i = 0; i < PortPackets - 1; i++)
        CHECK(post_to(port, i).value);
    CHECK(post_to(port, 9).error == 8);
    CHECK(object_reply(associate_request(second, port, event, 2)).c == NtInsufficientResources);
    CHECK(p->reserved == 1 && o->refs == 2);
    signal_wait_target(o);
    close_wait_object(primary);
    CHECK(p->count == PortPackets - 1 && p->refs == 1);
    for (unsigned i = 0; i < PortPackets - 1; i++)
        check_packet(get_from(port, 0, 0, 0), i);
    u64 manual = wait_object(OpenEvent, 1, 1);
    done = object_reply(associate_request(second, port, manual, 7));
    CHECK(!done.c && done.value == 1 && lookup(0, manual)->sync->signaled);
    check_packet(get_from(port, 0, 0, 0), 7);
    u64 sem = wait_object(OpenSemaphore, 1, 2);
    done = object_reply(associate_request(second, port, sem, 8));
    CHECK(!done.c && done.value == 1 && !lookup(0, sem)->sync->signaled);
    check_packet(get_from(port, 0, 0, 0), 8);
    CHECK(!object_reply(associate_request(second, port, event, 9)).c);
    close_wait_object(event);
    close_wait_object(port);
    CHECK(o->refs == 1 && p->refs == 1 && p->reserved == 1);
    release_all(0);
    CHECK(!p->refs && !p->reserved && !p->count && !o->refs && !o->waiting);
    for (unsigned i = 0; i < WaitPacketSlots; i++)
        CHECK(wait_object(NewWaitPacket, 1, 0));
    CHECK(object_reply((Message){.op = NewWaitPacket, .a = 1}).c == NtInsufficientResources);
    release_all(0);
}
