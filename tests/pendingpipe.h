// Drive the trusted broker with two private channels, including invalid
// requests that a well-behaved Win32 wrapper would never send.
static Message collect_pipe(unsigned owner, unsigned index) {
    return run(owner, (Message){.op = CollectRequest, .a = index});
}
static void pending_pipe_tests(void) {
    Message m = named(NewPipe);
    m.a |= 0x40000000u;
    u64 server = run(0, m).value;
    CHECK(lookup(0, server) && lookup(0, server)->cursor);
    Message connect = {.op = QueuePipeConnect, .value = server, .a = 4};
    CHECK(run(0, connect).error == 997);
    CHECK(run(0, connect).error == 87);
    CHECK(!pipe_notice(0) && collect_pipe(0, 4).error == 87);
    m = named(OpenDisk);
    m.c |= OverlappedOpen;
    u64 peer = run(1, m).value;
    CHECK(lookup(1, peer) && lookup(1, peer)->cursor);
    advance_requests();
    CHECK(pipe_notice(0) == 16 && !pipe_notice(1));
    CHECK(collect_pipe(1, 4).error == 87 && run(0, connect).error == 87);
    m = collect_pipe(0, 4);
    CHECK(m.value && !m.n && !m.a && !m.b && !m.c && !pipe_notice(0));
    CHECK(collect_pipe(0, 4).error == 87);
    CHECK(run(0, connect).error == 535);
    CHECK(cmd(0, ReadDisk, server, 1).error == 87);
    CHECK(cmd(1, WriteDisk, peer, 1).error == 87);
    CHECK(run(0, (Message){.op = CopyHandle, .value = server, .a = 1}).error == 50);
    u64 event = run(0, (Message){.op = OpenEvent, .a = 1, .b = 1}).value;
    Handle *e = lookup(0, event);
    CHECK(e && e->sync && e->sync->signaled);
    u64 denied = run(0, (Message){.op = OpenEvent, .value = SyncAccess | CanWait}).value;
    CHECK(lookup(0, denied));
    Message read = {
        .op = QueuePipeRead, .value = server, .n = 1, .a = 5, .b = 2, .completion_event = denied};
    CHECK(run(0, read).error == 5);
    read.completion_event = server;
    CHECK(run(0, read).error == 6);
    read.completion_event = event;
    read.c = DiskWithRoutine;
    CHECK(run(0, read).error == 87);
    read.c = 0;
    read.n = FileBytes + 1;
    CHECK(run(0, read).error == 87);
    read.n = 1;
    read.b = ThreadLimit;
    CHECK(run(0, read).error == 87);
    read.b = 2;
    CHECK(run(0, read).error == 997 && !e->sync->signaled && e->sync->refs == 2);
    // Both channels may use slot 5. Only the request from the matching
    // endpoint, thread and channel may be cancelled.
    Message other = {.op = QueuePipeRead, .a = 5, .n = 1, .value = peer};
    CHECK(run(1, other).error == 997);
    Message cancel = {.op = CancelRequests, .value = peer, .a = 32, .c = 1};
    CHECK(run(1, cancel).value && run(1, cancel).error == 1168);
    CHECK(!pipe_notice(0) && collect_pipe(1, 5).b == 0xc0000120u);
    cancel.value = server;
    cancel.c = 0;
    CHECK(run(0, cancel).value && !pipe_notice(0));
    read.completion_event = 0;
    read.a = 0;
    CHECK(run(0, read).error == 997);
    u64 alias = cmd(0, CopyHandle, server, 0).value;
    CHECK(alias && cmd(0, CloseObject, server, 0).value);
    CHECK(run(0, cancel).error == 6);
    Message write = {.op = QueuePipeWrite, .value = peer, .n = 2, .data = {'x', 'y'}};
    CHECK(run(1, write).a == 2);
    advance_requests();
    CHECK(pipe_store->ready[0] == 33 && pipe_notice(0) == 32);
    CHECK(e->sync->signaled && e->sync->refs == 1);
    CHECK(collect_pipe(0, 0).error == 87 && !pipe_notice(1));
    m = collect_pipe(0, 5);
    CHECK(m.value && m.n == 1 && m.a == 1 && !m.b && m.data[0] == 'x');
    CHECK(pipe_notice(0) == 1 && collect_pipe(0, 0).data[0] == 'y');
    // Release the caller's event handle while the broker keeps it pinned.
    SyncObject *pinned = e->sync;
    read.value = alias;
    read.completion_event = event;
    CHECK(run(0, read).error == 997 && !pinned->signaled && pinned->refs == 2);
    CHECK(cmd(0, CloseObject, event, 0).value && pinned->refs == 1);
    retire_thread(0, 2);
    CHECK(!pinned->refs && pinned->signaled && collect_pipe(0, 0).b == 0xc0000120u);
    CHECK(run(0, read).error == 87);
    // The last port slot is reserved before accepting a deferred request.
    u64 port = run(0, (Message){.op = CreatePort, .port_file = alias, .a = 123}).value;
    CHECK(port && lookup(0, port)->port);
    IoPort *q = lookup(0, port)->port;
    for (unsigned i = 1; i < PortPackets; i++)
        CHECK(cmd(0, PostPort, port, 16).value);
    read = (Message){.op = QueuePipeRead,
                     .value = alias,
                     .n = 3,
                     .io_context = 0xdeadbeef12345678ul,
                     .c = DiskWithContext};
    CHECK(run(0, read).error == 997 && q->reserved == 1);
    CHECK(cmd(0, PostPort, port, 16).error == 8 && q->count == PortPackets - 1);
    read.a = 1;
    CHECK(run(0, read).error == 8 && pipe_store->active[0] == 1);
    CHECK(cmd(0, CloseObject, alias, 0).value);
    CHECK(q->count == PortPackets && !q->reserved && q->refs == 1);
    PortEntry *last = &q->queue[PortPackets - 1];
    CHECK(last->key == 123 && last->status == 0xc0000120u && last->context == read.io_context &&
          !last->bytes);
    m = collect_pipe(0, 0);
    CHECK(m.b == last->status && !m.n && m.c == DiskWaitStatus);
    CHECK(cmd(0, CloseObject, port, 0).value && !q->refs);
    CHECK(cmd(0, CloseObject, denied, 0).value && cmd(1, CloseObject, peer, 0).value);
    CHECK(!pipe_store->active[0] && !pipe_store->active[1] && !pipe_notice(0) && !pipe_notice(1));
}
// A later one-byte write must not pass a pending two-byte write when the
// byte pipe has one free byte. Cancellation releases the next writer.
static void pending_write_tests(void) {
    Message m = named(NewPipe);
    m.a |= 0x40000000u;
    u64 server = run(0, m).value;
    u64 peer = run(1, named(OpenDisk)).value;
    CHECK(server && peer && lookup(0, server) && lookup(1, peer));
    Message write = {.op = QueuePipeWrite, .value = server, .n = FileBytes - 1};
    CHECK(run(0, write).a == FileBytes - 1);
    write.a = 5;
    write.n = 2;
    write.data[0] = 'a';
    write.data[1] = 'b';
    CHECK(run(0, write).error == 997);
    write.a = 0;
    write.n = 1;
    write.data[0] = 'c';
    CHECK(run(0, write).error == 997);
    advance_requests();
    CHECK(!pipe_notice(0));
    CHECK(cmd(1, ReadDisk, peer, 1).n == 1);
    advance_requests();
    m = collect_pipe(0, 5);
    CHECK(m.value && m.a == 2 && !m.b && !m.n && !pipe_notice(0));
    m = cmd(1, ReadDisk, peer, FileBytes);
    CHECK(m.n == FileBytes && m.data[FileBytes - 2] == 'a' && m.data[FileBytes - 1] == 'b');
    advance_requests();
    CHECK(collect_pipe(0, 0).a == 1 && cmd(1, ReadDisk, peer, 1).data[0] == 'c');
    write.n = FileBytes - 1;
    CHECK(run(0, write).a == FileBytes - 1);
    write.n = 2;
    CHECK(run(0, write).error == 997);
    write.n = 1;
    write.a = 1;
    write.data[0] = 'd';
    CHECK(run(0, write).error == 997);
    CHECK(run(0, (Message){.op = CancelRequests, .a = 1, .value = server, .c = 1}).value);
    advance_requests();
    CHECK(collect_pipe(0, 0).b == 0xc0000120u && collect_pipe(0, 1).a == 1);
    m = cmd(1, ReadDisk, peer, FileBytes);
    CHECK(m.n == FileBytes && m.data[FileBytes - 1] == 'd');
    CHECK(cmd(0, CloseObject, server, 0).value && cmd(1, CloseObject, peer, 0).value);
}
// A native context is an opaque application value. Keep the status block
// in the worker, pinning its slot even after the data has been collected.
static void native_packet_tests(void) {
    Message m = named(NewPipe);
    m.a |= 0x40000000u;
    u64 server = run(0, m).value;
    u64 peer = run(1, named(OpenDisk)).value;
    CHECK(lookup(0, server) && lookup(1, peer));
    u64 port = run(0, (Message){.op = CreatePort, .port_file = server, .a = 91}).value;
    CHECK(port && lookup(0, port)->port);
    Message read = {.op = QueuePipeRead,
                    .value = server,
                    .n = 2,
                    .a = 15,
                    .io_context = 0xfedcba9876543210ul,
                    .c = DiskWithContext | PipeNative};
    CHECK(run(0, read).error == 997 && cmd(1, WriteDisk, peer, 1).value);
    advance_requests();
    CHECK(pipe_store->held[0] == 0x8000 && pipe_notice(0) == 0x8000);
    m = collect_pipe(0, 15);
    CHECK(m.value && m.c == DiskWaitStatus && m.a == 1 && m.n == 1 && !m.b);
    CHECK(!pipe_notice(0) && run(0, read).error == 87);
    Message pop = {.op = ReadPort, .n = PortEntrySize, .value = port};
    CHECK(run(1, pop).error == 6 && pipe_store->held[0] == 0x8000);
    m = run(0, pop);
    CHECK(m.value && m.n == PortEntrySize && !pipe_store->held[0]);
    CHECK(decode(m.data, 8) == 91 && decode(m.data + 8, 8) == read.io_context);
    CHECK(decode(m.data + 24, 4) == 1 && decode(m.data + 28, 4) == 17);
    // Assignment to a blocked consumer cannot release the slot until
    // delivery. A thread that terminates instead drops its reservation.
    CHECK(run(0, read).error == 997);
    pop.c = RetainSet;
    pop.a = 3;
    CHECK(run(0, pop).c == PortDeferred);
    CHECK(cmd(1, WriteDisk, peer, 1).value);
    advance_requests();
    CHECK(collect_pipe(0, 15).value);
    assign_packets(0, 0);
    CHECK(port_resume(0, 3, 0) == 1 && pipe_store->held[0] == 0x8000);
    retire_thread(0, 3);
    CHECK(!pipe_store->held[0] && run(0, read).error == 997);
    CHECK(cmd(0, CloseObject, server, 0).value && pipe_store->held[0] == 0x8000);
    CHECK(collect_pipe(0, 15).b == 0xc0000120u);
    CHECK(cmd(0, CloseObject, port, 0).value && !pipe_store->held[0]);
    CHECK(cmd(1, CloseObject, peer, 0).value);
}
