// Both supported PEs have the 32-byte LLP64 OVERLAPPED layout. The
// in-memory disk can complete an operation during the call. A completion
// routine is still deferred until an alertable wait by the issuing thread.
static int overlap_transfer(unsigned id, u64 h, u64 buf, u32 length, u64 count, u64 ov, u64 fn) {
    int reading = id == ApiReadFile || id == ApiReadFileEx;
    int callback = id == ApiReadFileEx || id == ApiWriteFileEx;
    if (count)
        save(count, 4, 0);
    if (!ov)
        return error(87);
    access_at(ov, 32, R);
    access_at(ov, 16, W);
    if (!object_number(h))
        return error(6);
    u64 pos = load(ov + 16, 8);
    u64 tag = callback ? 0 : load(ov + 24, 8);
    u64 event = tag & ~1ul;
    if (event && !object_number(event))
        return error(6);
    if (callback && !apc_space(&apcs[running], fn))
        return 0;
    if (callback)
        access_at(fn, arm ? 4 : 1, X);
    if (overlapped_pipes) {
        Message kind = {.op = TypeDisk, .value = h};
        if (!rpc(&kind))
            return 0;
        if (kind.a == 3)
            return submit_async(reading ? QueuePipeRead : QueuePipeWrite, h, buf, length, count, ov,
                                fn);
    }
    if (!reading && length > VolumeBytes)
        return error(112);
    Message m = {.op = reading ? ReadAtDisk : WriteAtDisk,
                 .value = h,
                 .n = length > VolumeBytes ? VolumeBytes : length,
                 .a = pos,
                 .b = pos >> 32,
                 .c = pos == ~0ul && !reading ? 2 : 1,
                 .completion_event = event,
                 .io_context = ov};
    if (callback)
        m.c |= DiskWithRoutine;
    else if (!(tag & 1))
        m.c |= DiskWithContext | (reading && !event ? DiskWaitStatus : 0);
    if (!callback)
        save(ov, 8, OverlapPending);
    if (!disk_transfer(&m, buf, reading, 1)) {
        // A synchronous transfer can complete with a lock conflict before
        // ReadFile or WriteFile returns FALSE. The operation is not pending.
        if (!callback && m.error == 33 && m.c == DiskSyncConflict) {
            save(ov + 8, 8, 0);
            save(ov, 8, native_error(m.error));
        }
        return 0;
    }
    if (m.c == DiskWaitStatus)
        return error(997);
    u32 status = reading && length && !m.n ? NtEof : 0;
    save(ov + 8, 8, m.n);
    save(ov, 8, status);
    if (count)
        save(count, 4, m.n);
    // EOF is an I/O completion, unlike rejection of the handle or access mask.
    if (callback)
        append_apc(&apcs[running], (UserApc){fn, dos_status(status), m.n, ov});
    else if (status)
        return error(dos_status(status));
    return 1;
}
static int overlap_result(unsigned id, const u64 *a) {
    if (!a[1] || !a[2])
        return error(87);
    access_at(a[1], 16, R);
    access_at(a[2], 4, W);
    int extended = id == ApiGetOverlappedResultEx;
    u64 flags = id == ApiWSAGetOverlappedResult ? a[4] : 0;
    if (pending_io && load(a[1], 4) == OverlapPending)
        collect_pending(1);
    if (load(a[1], 4) == OverlapPending) {
        if (!(u32)a[3])
            return error(996);
        u64 event = load(a[1] + 24, 8) & ~1ul;
        int alertable = extended && (u32)a[4];
        if (nesting || in_callback)
            fail("blocking result query inside notification", id);
        u64 end;
        u32 r = try_wait_timed(1, 0, event ? event : a[0], 0,
                               has_apc(alertable) ? InterruptSet : RetainSet, 0,
                               extended ? (u32)a[3] : 0xffffffffu, &end);
        if (r == WaitFailed)
            return 0;
        if (r == WaitIoCompletion)
            return error(alert_apc());
        if (r == WaitTimedOut) {
            result_waits[running] = (ResultWait){a[1], a[2], extended, flags};
            threads[running].alertable = alertable;
            return block_deadline(WAIT_SET_BASE + running, 0, end, 0);
        }
    }
    if (io_notices)
        collect_pending(0);
    u32 err = result_status(a[1], a[2], flags);
    if (err || extended)
        last_error = err;
    return !err;
}
