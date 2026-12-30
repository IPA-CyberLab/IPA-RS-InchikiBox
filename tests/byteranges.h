// Exercise the broker independently of either instruction decoder.
static u32 lock_bytes(unsigned who, u64 handle, u32 operation, u64 start, u64 n) {
    Message m = {.op = ChangeByteRange, .n = 16, .value = handle, .a = operation};
    encode(m.data, 8, start);
    encode(m.data + 8, 8, n);
    object_request(who, &m);
    CHECK(!m.n && m.value == !m.error);
    return m.error;
}
static void byte_range_checks(void) {
    release_all(0);
    release_all(1);
    unsigned initial = file_count;
    CHECK(!used_ranges);
    Message open = {.op = OpenDisk, .n = 2, .a = 3, .b = 7, .c = 1, .data = {'L', 0}};
    object_request(0, &open);
    CHECK(open.value != ~0ul && !open.error);
    u64 id = open.value;
    Handle *a = lookup(0, id);
    CHECK(a && a->cursor && a->cursor->completed);
    CHECK(!lock_bytes(0, id, RangeTry | RangeExclusive, 4, 1));
    Message modes = {.op = SetPortModes, .value = id};
    object_request(0, &modes);
    CHECK(modes.value && !modes.error && a->cursor->completed && !a->cursor->modes);
    modes = (Message){.op = SetPortModes, .value = id, .a = FileSkipSignal};
    object_request(0, &modes);
    CHECK(modes.error == 87 && !a->cursor->modes && !a->cursor->completed);
    CHECK(!lock_bytes(0, id, RangeRelease, 4, 1) && !a->cursor->completed);
    Message put = {.op = WriteDisk, .n = 4, .value = id, .data = {9, 8, 7, 6}};
    object_request(0, &put);
    CHECK(put.value && put.n == 4);
    u32 rev = a->file->revision;
    enum { X = RangeExclusive | RangeTry, S = RangeTry, U = RangeRelease };
    CHECK(lock_bytes(1, id, X, 0, 1) == 6);
    CHECK(lock_bytes(0, id, 8, 1, 1) == 87);
    CHECK(lock_bytes(0, id, X, ~0ul, 2) == 87);
    CHECK(lock_bytes(0, id, X, 7, ~0ul) == 87);
    Message short_request = {.op = ChangeByteRange, .n = 8, .value = id, .a = X};
    object_request(0, &short_request);
    CHECK(short_request.error == 87 && !short_request.n && !short_request.value && !used_ranges);

    unsigned slot = free_slot(1, OpenCount);
    CHECK(slot < OpenCount);
    Handle *b = handles[1] + slot;
    share_handle(b, a, 0);
    u64 other = issue_handle(1, slot);
    CHECK(b->cursor == a->cursor && lookup(1, other) == b);
    CHECK(!lock_bytes(0, id, X, 3, 0));
    CHECK(!range_permits(1, b, 2, 4, 0) && !range_permits(1, b, 2, 4, 1));
    CHECK(range_permits(1, b, 2, 1, 1) && range_permits(1, b, 3, 3, 1));
    CHECK(lock_bytes(1, other, X, 2, 4) == 33);
    CHECK(!lock_bytes(1, other, X, 2, 1) && !lock_bytes(1, other, X, 3, 3));
    CHECK(lock_bytes(1, other, U, 3, 0) == 158 && lock_bytes(0, id, U, 2, 0) == 158);
    CHECK(!lock_bytes(0, id, U, 3, 0) && lock_bytes(0, id, U, 3, 0) == 158);
    CHECK(!lock_bytes(1, other, U, 2, 1) && !lock_bytes(1, other, U, 3, 3));
    CHECK(!used_ranges && !lock_bytes(1, other, X, 2, 4));
    CHECK(lock_bytes(0, id, X, 3, 0) == 33 && !lock_bytes(1, other, U, 2, 4));
    CHECK(!lock_bytes(0, id, X, 1, 2));
    CHECK(!lock_bytes(0, id, S, 1, 2));
    CHECK(lock_bytes(1, other, S, 1, 2) == 33);
    CHECK(lock_bytes(1, other, U, 1, 2) == 158);
    // An explicit offset seeks before the range check, including
    // through the duplicate. Failed transfers cannot advance past it.
    CHECK(a->cursor->offset == 4 && b->cursor == a->cursor);
    Message read = {.op = ReadAtDisk, .n = 2, .c = 1, .value = other};
    object_request(1, &read);
    CHECK(read.error == 33 && read.c == DiskReadConflict && !read.n && !read.value &&
          !b->cursor->offset && a->cursor->completed);
    put = (Message){.op = WriteAtDisk, .n = 1, .a = 1, .c = 1, .value = other, .data = {0xff}};
    object_request(1, &put);
    CHECK(put.error == 33 && put.c != DiskReadConflict && !put.n && !put.value &&
          a->cursor->offset == 1 && !b->cursor->completed && a->file->bytes[1] == 8 &&
          a->file->revision == rev);
    CHECK(!lock_bytes(0, id, U, 1, 2));
    read = (Message){.op = ReadAtDisk, .n = 2, .c = 1, .value = other};
    object_request(1, &read);
    CHECK(read.value && read.n == 2 && read.data[0] == 9 && read.data[1] == 8 &&
          a->cursor->offset == 2);
    put = (Message){.op = WriteDisk, .n = 4, .value = id};
    object_request(0, &put);
    CHECK(put.error == 33 && !put.value && !put.n && a->cursor->offset == 2 &&
          !b->cursor->completed);
    CHECK(a->file->revision == rev && a->file->length == 4 && a->file->bytes[2] == 7);
    CHECK(!lock_bytes(0, id, U, 1, 2) && !used_ranges);
    // The final byte of the signed offset space is representable.
    CHECK(!lock_bytes(0, id, X, (1ul << 63) - 1, 1));
    CHECK(lock_bytes(1, other, X, (1ul << 63) - 1, 1) == 33);
    for (unsigned i = 1; i < RangeLimit; i++)
        CHECK(!lock_bytes(0, id, X, i, 1));
    CHECK(used_ranges == RangeLimit);
    CHECK(lock_bytes(0, id, X, RangeLimit, 1) == 167);
    CHECK(!lock_bytes(0, id, U, 1, 1) && !lock_bytes(1, other, X, 1, 1));
    release_all(0);
    CHECK(used_ranges == 1 && b->cursor->refs == 1);
    CHECK(!lock_bytes(1, other, X, 2, 1));
    release_all(1);
    CHECK(!used_ranges);
    Message remove = {.op = DeleteDisk, .n = 2, .data = {'L', 0}};
    object_request(0, &remove);
    CHECK(remove.value && !remove.error && file_count == initial);
}

static Message lock_request(unsigned p, Message m) {
    object_request(p, &m);
    return m;
}
static void pending_lock_checks(void) {
    // Separate clients with fresh thread tables. Real time and instruction
    // scheduling must not influence the grant, cancellation or close order.
    terminated[0] = terminated[1] = 0;
    unsigned initial = file_count;
    Message create = {.op = OpenDisk, .n = 2, .a = 3 | CanWait, .b = 7, .c = 1, .data = {'R', 0}};
    u64 owner = lock_request(0, create).value;
    create.c = OverlappedOpen | 3;
    u64 other = lock_request(1, create).value;
    Handle *opened = lookup(1, other);
    CHECK(lookup(0, owner) && opened && opened->cursor && opened->cursor->overlapped);
    CHECK(!lock_bytes(0, owner, RangeTry | RangeExclusive, 2, 4));
    unsigned old = used_ranges;
    Message copy = {.op = CopyHandle, .value = other};
    u64 alias = lock_request(1, copy).value;
    CHECK(lookup(1, alias) && lookup(1, alias)->cursor == opened->cursor);
    u64 ev = lock_request(1, (Message){.op = OpenEvent, .a = 1, .b = 1}).value;
    SyncObject *e = lookup(1, ev)->sync;
    CHECK(e && e->signaled);
    unsigned refs = e->refs;
    Message op = {.op = QueueRangeLock,
                  .value = other,
                  .completion_event = ev,
                  .a = 3,
                  .b = 4,
                  .c = RangeExclusive,
                  .n = 16};
    encode(op.data, 8, 5);
    encode(op.data + 8, 8, 1);
    Message bad = op;
    bad.n = 15;
    CHECK(lock_request(1, bad).error == 87);
    bad = op;
    bad.c |= 0x100;
    CHECK(lock_request(1, bad).error == 87);
    bad = op;
    bad.completion_event = alias;
    CHECK(lock_request(1, bad).error == 6);
    bad = op;
    bad.completion_event =
        lock_request(1, (Message){.op = OpenEvent, .value = SyncAccess | CanWait}).value;
    CHECK(lock_request(1, bad).error == 5);
    CHECK(!pipe_store->active[1] && used_ranges == old && e->refs == refs && e->signaled);
    e->signaled = opened->cursor->completed = 0;
    Message attempt = op;
    attempt.c |= RangeTry;
    CHECK(lock_request(1, attempt).error == 33);
    CHECK(e->signaled && e->refs == refs && opened->cursor->completed &&
          !pipe_store->active[1] && !pipe_notice(1));
    Message result = lock_request(1, op);
    CHECK(!opened->cursor->completed);
    CHECK(result.error == 997 && !result.value && !result.c && !result.n && !e->signaled &&
          e->refs == refs + 1);
    CHECK(lock_request(1, op).error == 87);
    Message collect = {.op = CollectRequest, .a = 3};
    CHECK(lock_request(1, collect).error == 87);
    Message cancel = {.op = CancelRequests, .value = owner, .a = 8, .c = 1};
    CHECK(lock_request(0, cancel).error == 1168);
    CHECK(lock_request(1, (Message){.op = CloseObject, .value = other}).value);
    advance_requests();
    CHECK(!pipe_notice(1) && pipe_store->active[1] == 8 && !e->signaled);
    CHECK(!lock_bytes(0, owner, RangeRelease, 2, 4));
    advance_requests();
    CHECK(!pipe_notice(0) && pipe_notice(1) == 8 && !pipe_store->active[1] && e->signaled &&
          e->refs == refs);
    CHECK(lock_request(0, collect).error == 87);
    result = lock_request(1, collect);
    CHECK(result.value && !result.n && !result.a && !result.b && !result.c);
    CHECK(lock_bytes(0, owner, RangeTry, 5, 1) == 33 && !lock_bytes(1, alias, RangeRelease, 5, 1));
    CHECK(!used_ranges);
    CHECK(!lock_bytes(0, owner, RangeTry | RangeExclusive, 2, 4));
    op.value = alias;
    CHECK(lock_request(1, op).error == 997);
    retire_thread(1, 4);
    CHECK(e->refs == refs && e->signaled && pipe_notice(1) == 8);
    result = lock_request(1, collect);
    CHECK(result.value && result.b == 0xc0000120u && !result.a && !result.n);
    CHECK(lock_request(1, op).error == 87);
    op.b = 2;
    CHECK(lock_request(1, op).error == 997);
    // A different process can retain the same open, but cannot inherit
    // the pending lock or keep it alive after the issuing process closes.
    unsigned slot = free_slot(0, OpenCount);
    CHECK(slot < OpenCount);
    share_handle(handles[0] + slot, lookup(1, alias), 0);
    u64 inherited = issue_handle(0, slot);
    CHECK(lock_request(1, (Message){.op = CloseObject, .value = alias}).value);
    CHECK(pipe_notice(1) == 8 && e->signaled && e->refs == refs);
    CHECK(!lock_bytes(0, owner, RangeRelease, 2, 4));
    advance_requests();
    CHECK(lock_request(1, collect).b == 0xc0000120u && !used_ranges);
    CHECK(!lock_bytes(0, inherited, RangeTry | RangeExclusive, 5, 1));
    // A synchronous open requests suspension of just the issuing thread.
    op.value = owner;
    op.completion_event = 0;
    result = lock_request(0, op);
    CHECK(result.error == 997 && result.c == WatchBlocking && !pipe_notice(0));
    CHECK(lock_request(0, (Message){.op = CloseObject, .value = inherited}).value);
    advance_requests();
    CHECK(pipe_notice(0) == 8 && !lock_request(0, collect).b && used_ranges == 1);
    release_all(0);
    release_all(1);
    CHECK(!used_ranges && !pipe_store->active[0] && !pipe_store->active[1] && !pipe_notice(0) &&
          !pipe_notice(1));
    CHECK(lock_request(0, (Message){.op = DeleteDisk, .n = 2, .data = {'R', 0}}).value &&
          file_count == initial);
}

// A failed, nonblocking acquisition still has a status and context. No
// failed attempt may consume a reserved packet slot or leave a waiter.
static void lock_port_checks(void) {
    terminated[0] = terminated[1] = 0;
    unsigned initial = file_count;
    Message create = {.op = OpenDisk, .n = 2, .a = 3 | CanWait, .b = 7, .c = 1, .data = {'T', 0}};
    u64 owner = lock_request(1, create).value;
    create.c = OverlappedOpen | 3;
    u64 file = lock_request(0, create).value;
    CHECK(!lock_bytes(1, owner, RangeTry | RangeExclusive, 4, 1));
    u64 handle = lock_request(0, (Message){.op = CreatePort, .port_file = file, .a = 42}).value;
    Handle *opened = lookup(0, file);
    CHECK(opened && opened->cursor && opened->cursor->port && opened->cursor->completed);
    IoPort *port = opened->cursor->port;
    CHECK(handle && !port->count && !port->reserved);
    u64 ev = lock_request(0, (Message){.op = OpenEvent, .a = 1}).value;
    SyncObject *e = lookup(0, ev)->sync;
    CHECK(e && !e->signaled);
    unsigned old = e->refs;
    Message op = {.op = QueueRangeLock,
                  .value = file,
                  .completion_event = ev,
                  .io_context = 0x654321ff12345678ul,
                  .c = DiskWithContext | RangeTry | RangeExclusive,
                  .n = 16};
    encode(op.data, 8, 4);
    encode(op.data + 8, 8, 1);
    for (unsigned i = 0; i < PortPackets; i++)
        CHECK(post_to(handle, i).value);
    CHECK(lock_request(0, op).error == 8 && !e->signaled && port->count == PortPackets);
    check_packet(get_from(handle, 0, 0, 1), 0);
    CHECK(lock_request(0, op).error == 33 && e->signaled && port->count == PortPackets);
    CHECK(!port->reserved && e->refs == old && !pipe_notice(0) && !pipe_store->active[0]);
    for (unsigned i = 1; i < PortPackets; i++)
        check_packet(get_from(handle, 0, 0, 1), i);
    Message m = get_from(handle, 0, 0, 1);
    CHECK(m.value && m.n == PortEntrySize && decode(m.data, 8) == 42 &&
          decode(m.data + 8, 8) == op.io_context && decode(m.data + 16, 8) == 0xc0000055u &&
          !decode(m.data + 24, 8));
    CHECK(lock_request(
              0, (Message){.op = SetPortModes, .value = file, .a = FileSkipSignal | FileSkipPacket})
              .value);
    e->signaled = 0;
    CHECK(lock_request(0, op).error == 33 && e->signaled && !opened->cursor->completed &&
          !port->count && !port->reserved && used_ranges == 1);
    release_all(0);
    release_all(1);
    CHECK(!port->refs && !used_ranges && !port_users[0][0]);
    CHECK(lock_request(0, (Message){.op = DeleteDisk, .n = 2, .data = {'T', 0}}).value &&
          file_count == initial);
}
