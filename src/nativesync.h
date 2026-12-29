// NT timeouts are signed counts of 100 ns. Positive values are UTC
// FILETIMEs, negative ones are relative. Record the monotonic deadline
// once, not after every scheduling quantum.
static u64 native_deadline(u64 ticks) {
    if (!ticks)
        return 0;
    if (ticks >> 63)
        ticks = 0ul - ticks;
    else {
        u64 utc = wall_ticks(0);
        if (ticks <= utc)
            return 0;
        ticks -= utc;
    }
    Message now = {.op = Timestamp};
    u64 base = rpc(&now);
    return ticks > (~1ul - base) / 100 ? ~1ul : base + ticks * 100;
}
static u32 native_wait(unsigned id, const u64 *a) {
    int many = id == ApiNtWaitForMultipleObjects, delay = id == ApiNtDelayExecution;
    int alertable = !!(u8)a[delay ? 0 : many ? 3 : 1];
    if (many && (u32)a[2] > 1)
        return NtBadParameter;
    u64 ptr = a[delay ? 1 : many ? 4 : 2];
    if (delay && !ptr)
        return NtFault;
    u64 ticks = ptr ? load(ptr, 8) : 0;
    u64 end = ptr ? native_deadline(ticks) : ~0ul;
    if (end && nesting)
        fail("blocking NT wait inside guest callback", id);
    if (delay) {
        if (has_apc(alertable))
            return alert_apc();
        if (!end) {
            if (!ticks)
                return request_yield(ReportNtYield);
            yield_thread = 1;
            return 0;
        }
        threads[running].alertable = alertable;
        return block_deadline(0, 0, end, 1);
    }
    int flags = has_apc(alertable) ? InterruptSet : end ? RetainSet : 0;
    u64 result = try_wait(many ? (u32)a[0] : 1, many, a[many], many && !(u32)a[2], flags, 0);
    if (result == WaitIoCompletion)
        return alert_apc();
    if (result == WaitFailed)
        return native_error(last_error);
    if (result == WaitTimedOut && end) {
        threads[running].alertable = alertable;
        return block_deadline(WAIT_SET_BASE + running, 0, end, 1);
    }
    return result;
}
// The key and APC context are opaque values. Neither is a pointer
// the broker may follow, or a routine the interpreter should invoke.
static u32 native_wait_packet(unsigned id, const u64 *a) {
    Message m = {0};
    u64 out = 0;
    if (id == ApiNtCreateWaitCompletionPacket) {
        if (!a[0])
            return NtFault;
        out = a[0];
        access_at(out, 8, W);
        u32 status = unnamed_attributes(&m, a[2]);
        if (status || m.inherit)
            return status ? status : NtUnsupported;
        m.op = NewWaitPacket;
        m.a = a[1];
    } else if (id == ApiNtAssociateWaitCompletionPacket) {
        out = a[7];
        if (out)
            access_at(out, 1, W);
        m.op = BindWaitPacket;
        m.value = a[0];
        m.a = a[5];
        m.n = WaitPacketBytes;
        for (unsigned i = 0; i < 4; i++)
            encode(m.data + 8 * i, 8, a[i + 1]);
        encode(m.data + 32, 8, a[6]);
    } else {
        m.op = CancelWaitPacket;
        m.value = a[0];
        m.a = !!(u8)a[1];
    }
    u64 result = rpc(&m);
    if (!m.c && out)
        save(out, id == ApiNtCreateWaitCompletionPacket ? 8 : 1, result);
    return m.c;
}
// PUBLIC_OBJECT_BASIC_INFORMATION for private wait-completion packets.
// Return scalar counts, never broker object addresses or uninitialized data.
static u32 native_object_info(const u64 *a) {
    enum { BasicBytes = 56 };
    if ((u32)a[1])
        return NtUnsupported;
    if (a[4])
        access_at(a[4], 4, W);
    if ((u32)a[3] < BasicBytes) {
        if (a[4])
            save(a[4], 4, BasicBytes);
        return NtShort;
    }
    if (!a[2])
        return NtFault;
    access_at(a[2], BasicBytes, W);
    Message m = {.op = QueryWaitPacket, .value = a[0]};
    u64 granted = rpc(&m);
    if (m.c)
        return m.c;
    save(a[2], 4, m.inherit);
    save(a[2] + 4, 4, granted);
    save(a[2] + 8, 4, m.a);
    save(a[2] + 12, 4, m.b);
    for (unsigned i = 16; i < BasicBytes; i += 8)
        save(a[2] + i, 8, 0);
    if (a[4])
        save(a[4], 4, BasicBytes);
    return 0;
}
static u32 native_sync(unsigned id, const u64 *a) {
    if (id == ApiNtQueryObject)
        return native_object_info(a);
    if (id == ApiRtlWakeAddressSingle || id == ApiRtlWakeAddressAll) {
        wake_address(a[0], id == ApiRtlWakeAddressSingle);
        return 0;
    }
    if (id == ApiRtlWaitOnAddress) {
        int same = address_equal(a);
        if (same < 0)
            return NtBadParameter;
        if (!same)
            return 0;
        u64 deadline = a[3] ? native_deadline(load(a[3], 8)) : ~0ul;
        if (!deadline)
            return WaitTimedOut;
        enqueue_address(a[0]);
        return block_deadline(LOCAL_WAIT, 0, deadline, 1);
    }
    if (id == ApiNtCreateWaitCompletionPacket || id == ApiNtAssociateWaitCompletionPacket ||
        id == ApiNtCancelWaitCompletionPacket)
        return native_wait_packet(id, a);
    if (id == ApiNtQueryPerformanceCounter) {
        if (!a[0])
            return NtFault;
        access_at(a[0], 8, W);
        if (a[1])
            access_at(a[1], 8, W);
        save(a[0], 8, performance_ticks());
        if (a[1])
            save(a[1], 8, GuestFrequency);
        return 0;
    }
    if (id == ApiNtQuerySystemTime) {
        if (!a[0])
            return NtFault;
        access_at(a[0], 8, W);
        save(a[0], 8, wall_ticks(0));
        return 0;
    }
    if (id == ApiNtWaitForMultipleObjects || id == ApiNtWaitForSingleObject ||
        id == ApiNtDelayExecution)
        return native_wait(id, a);
    Message m = {.c = running};
    if (id == ApiNtCreateEvent || id == ApiNtCreateSemaphore) {
        if (!a[0])
            return NtFault;
        access_at(a[0], 8, W);
        u32 e = unnamed_attributes(&m, a[2]);
        if (e)
            return e;
        if (((u32)a[1] & ~0x1f0003u))
            return NtUnsupported;
        m.value = SyncAccess | (u32)a[1];
        if (id == ApiNtCreateEvent) {
            if ((u32)a[3] > 1)
                return NtBadParameter;
            m.op = OpenEvent;
            m.a = !(u32)a[3]; // NotificationEvent persists until cleared.
            m.b = !!(u8)a[4];
        } else {
            m.op = OpenSemaphore;
            m.a = a[3];
            m.b = a[4];
        }
        u64 handle = rpc(&m);
        if (!handle)
            return native_error(m.error);
        save(a[0], 8, handle);
        return 0;
    }
    m.value = a[0];
    u64 previous = a[1];
    switch (id) {
    case ApiNtReleaseSemaphore:
        m.op = PostSemaphore;
        m.a = a[1];
        previous = a[2];
        break;
    case ApiNtClearEvent:
        previous = 0;
        m.op = Reset;
        break;
    case ApiNtSetEvent:
        m.op = Signal;
        break;
    case ApiNtResetEvent:
        m.op = Reset;
        break;
    default:
        fail("native sync API", id);
    }
    if (previous)
        access_at(previous, 4, W);
    if (!rpc(&m))
        return native_error(m.error);
    if (previous)
        save(previous, 4, m.b);
    if (m.op != Reset && thread_count > 1)
        yield_thread = 1;
    return 0;
}
