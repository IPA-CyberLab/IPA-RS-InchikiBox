// Exercise the broker directly. These checks do not depend on Windows
// scheduler timing, wall time, the current thread's bitness or any PE.
static Message post_to(u64 handle, u32 value) {
    Message m = {.op = PostPort, .value = handle, .n = 16, .a = value};
    encode(m.data, 8, 0x1234567800000000ul + value);
    encode(m.data + 8, 8, 0xabcd987600000000ul + value);
    object_request(0, &m);
    return m;
}
static Message get_from(u64 handle, unsigned slot, unsigned flags, unsigned active) {
    Message m = {
        .op = ReadPort, .value = handle, .a = slot, .b = active, .c = flags, .n = PortEntrySize};
    object_request(0, &m);
    return m;
}
static void check_packet(Message got, unsigned value) {
    CHECK(got.value && got.n == PortEntrySize && !got.c);
    CHECK(decode(got.data, 8) == 0x1234567800000000ul + value);
    CHECK(decode(got.data + 8, 8) == 0xabcd987600000000ul + value);
    CHECK(!decode(got.data + 16, 8) && decode(got.data + 24, 8) == value);
}
static void port_tests(void) {
    Message m = {.op = CreatePort, .c = 1};
    object_request(0, &m);
    u64 first = m.value;
    Handle *h = lookup(0, first);
    CHECK(h && h->port && h->port->refs == 1);
    IoPort *p = h->port;
    m = (Message){.op = PostPort, .value = first, .n = 16};
    object_request(1, &m);
    CHECK(m.error == 6 && !m.value && !m.n && !p->count);
    m = (Message){.op = PostPort, .value = first, .n = 15};
    object_request(0, &m);
    CHECK(m.error == 87 && !m.value && !m.n && !p->count);
    m = (Message){.op = ReadPort, .value = first, .a = 0, .n = PortEntrySize + 1};
    object_request(0, &m);
    CHECK(m.error == 87 && !m.value && !m.n);
    CHECK(get_from(first, ThreadLimit, 0, 0).error == 87);
    CHECK(get_from(first, 0, 0, 1u << ThreadLimit).error == 87);
    CHECK(get_from(first, 1, InterruptSet, 0).error == WaitIoCompletion);
    CHECK(get_from(first, 1, RetainSet, 0).c == PortDeferred);
    CHECK(get_from(first, 2, RetainSet, 0).c == PortDeferred);
    CHECK(post_to(first, 31).value && post_to(first, 32).value);
    assign_packets(0, 0);
    CHECK(port_resume(0, 2, 0) == 1 && !port_resume(0, 1, 0));
    CHECK(p->count == 1);
    check_packet(get_from(first, 2, 0, 4), 31);
    assign_packets(0, 4);
    CHECK(!port_resume(0, 1, 0) && p->count == 1);
    // Parking the currently associated thread releases one concurrency slot.
    assign_packets(0, 0);
    CHECK(port_resume(0, 1, 0) == 1 && !p->count);
    check_packet(get_from(first, 1, 0, 2), 32);
    CHECK(get_from(first, 3, RetainSet, 0).c == PortDeferred);
    m = (Message){.op = InterruptPort, .a = 3};
    object_request(1, &m);
    CHECK(!m.value && m.error == 87 && !port_resume(0, 3, 0));
    object_request(0, &m);
    CHECK(m.value && port_resume(0, 3, 0) == 1);
    CHECK(get_from(first, 3, 0, 0).error == WaitIoCompletion);
    CHECK(get_from(first, 3, RetainSet, 0).c == PortDeferred);
    CHECK(port_resume(0, 3, 1) == 1 && get_from(first, 3, 0, 0).error == WaitTimedOut);
    m = (Message){.op = CopyHandle, .value = first, .a = 1};
    object_request(0, &m);
    CHECK(!m.value && m.error == 50);
    m = (Message){.op = CopyHandle, .value = first};
    object_request(0, &m);
    u64 copy = m.value;
    CHECK(lookup(0, copy)->port == p && p->refs == 2);
    CHECK(get_from(first, 4, RetainSet, 0).c == PortDeferred);
    m = (Message){.op = CloseObject, .value = first};
    object_request(0, &m);
    CHECK(!lookup(0, first) && p->refs == 1);
    assign_packets(0, 0);
    CHECK(port_resume(0, 4, 0) == 1 && get_from(first, 4, 0, 0).error == PortAbandoned);
    CHECK(get_from(first, 4, 0, 0).error == 6);
    Message file = open_msg(OpenDisk);
    file.data[0] = 'p';
    file.c = OverlappedOpen | 1;
    file.a = CanWait | 3;
    object_request(0, &file);
    Handle *disk = lookup(0, file.value);
    CHECK(disk && !disk->cursor->port);
    m = (Message){
        .op = CreatePort, .value = copy, .port_file = file.value, .b = 0x77777777, .a = 0xf000};
    object_request(0, &m);
    CHECK(m.value == copy && p->refs == 2 && disk->cursor->port == p);
    CHECK(disk->cursor->completed && !p->count);
    object_request(0, &m);
    CHECK(m.error == 87 && !m.value && p->refs == 2);
    m = (Message){.op = HandleAttributes, .value = file.value, .a = Inheritable, .b = Inheritable};
    object_request(0, &m);
    CHECK(!m.value && m.error == 50 && !disk->flags);
    for (unsigned i = 0; i < PortPackets; i++)
        CHECK(post_to(copy, i).value);
    CHECK(post_to(copy, 600).error == 8);
    Message write = {.op = WriteAtDisk,
                     .value = file.value,
                     .n = 1,
                     .data = {'X'},
                     .c = DiskWithContext | 1,
                     .io_context = 0x9abc135724680000ul};
    m = write;
    object_request(0, &m);
    CHECK(!m.value && !m.n && m.error == 8 && !disk->file->length && disk->cursor->completed);
    check_packet(get_from(copy, 0, 0, 1), 0);
    object_request(0, &write);
    CHECK(write.value && write.n == 1 && disk->file->length == 1 && p->count == PortPackets);
    for (unsigned i = 1; i < PortPackets; i++)
        check_packet(get_from(copy, 0, 0, 1), i);
    m = get_from(copy, 0, 0, 1);
    CHECK(m.value && m.n == PortEntrySize && decode(m.data, 8) == 0x777777770000f000ul);
    CHECK(decode(m.data + 8, 8) == 0x9abc135724680000ul && decode(m.data + 24, 8) == 1);
    CHECK(get_from(copy, 0, 0, 1).error == WaitTimedOut);
    // The broker distinguishes an IO status block from a user-posted value,
    // even if the caller posts the same 64-bit number as the I/O context.
    Message deferred = {.op = ReadAtDisk,
                        .value = file.value,
                        .n = 1,
                        .c = DiskWithContext | DiskWaitStatus | 1,
                        .io_context = 0xabcd987600000001ul};
    CHECK(post_to(copy, 1).value);
    check_packet(get_from(copy, 0, 0, 1), 1);
    m = deferred;
    object_request(0, &m);
    CHECK(m.value && m.c == DiskWaitStatus && !disk->cursor->completed && p->count == 1);
    CHECK(post_to(copy, 1).value);
    m = get_from(copy, 0, 0, 1);
    CHECK(m.value && decode(m.data + 28, 4) == 1 && disk->cursor->completed);
    check_packet(get_from(copy, 0, 0, 1), 1);
    // Close the file with an EOF packet queued and re-use the cursor.
    // The pending status still belongs to the original request.
    m = deferred;
    m.a = 42;
    object_request(0, &m);
    CHECK(m.value && !m.n && !disk->cursor->completed);
    m = (Message){.op = CloseObject, .value = file.value};
    object_request(0, &m);
    CHECK(p->refs == 1);
    Message reopened = open_msg(OpenDisk);
    reopened.data[0] = 'p';
    reopened.c = OverlappedOpen | 3;
    reopened.a = CanWait | 3;
    object_request(0, &reopened);
    disk = lookup(0, reopened.value);
    CHECK(disk && disk->cursor->completed);
    m = (Message){.op = CreatePort, .value = copy, .port_file = reopened.value};
    object_request(0, &m);
    CHECK(m.value == copy && p->refs == 2 && disk->cursor->completed);
    // A new pending request must not be signaled by a packet with
    // an older binding, even when the same cursor slot was reused.
    m = (Message){.op = SetPortModes, .value = reopened.value, .a = FileSkipSignal};
    object_request(0, &m);
    CHECK(m.value && !disk->cursor->completed);
    m = get_from(copy, 0, 0, 1);
    CHECK(m.value && decode(m.data + 16, 8) == 0xc0000011ul && decode(m.data + 28, 4) == 1);
    CHECK(!disk->cursor->completed);
    m = (Message){.op = CloseObject, .value = copy};
    object_request(0, &m);
    CHECK(p->refs == 1 && disk->cursor->port == p);
    release_all(0);
    CHECK(!p->refs && !port_users[0][0]);
    m = (Message){.op = DeleteDisk, .n = 2, .data = {'p'}};
    object_request(0, &m);
    CHECK(m.value);
}
