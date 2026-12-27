// Worker-owned posted messages and synthetic paints/timers share the
// Windows queue flags with input still held by this session's broker.
static u32 queue_types(MessageQueue *q, u64 now, u64 *next_timer) {
    u32 local = q->quit_pending || q->quit_hint ? QsPosted : 0, due = 0;
    for (unsigned i = 0; i < q->count; i++)
        local |= q->items[i].kind;
    for (unsigned i = 0; i < TimerLimit; i++) {
        GuiTimer *t = &timers[i];
        if (!t->id || t->owner != running)
            continue;
        u64 tick = session_start + t->due;
        if (tick <= now)
            due |= QsTimer;
        else if (tick < *next_timer)
            *next_timer = tick;
    }
    if (window.hwnd && window.owner == running) {
        if (pending_paint())
            due |= QsPaint;
        Message snapshot = {.op = Key, .b = 3};
        local |= (u32)rpc(&snapshot);
        q->changed |= snapshot.a;
    }
    q->changed |= due & ~q->synthetic;
    q->synthetic = due;
    local |= due;
    q->changed &= local;
    return local;
}
// Looking without removing also makes input old. A range filter clears
// QS_POSTMESSAGE, while QS_ALLPOSTMESSAGE survives a filtered scan.
static void message_seen(const u64 *a) {
    MessageQueue *q = &queues[running];
    if (!a[1] && !(u32)a[2] && !(u32)a[3])
        q->changed = 0;
    else
        q->changed &= QsAllPost;
    q->synthetic &= ~QsTimer;
}
static u32 message_status(unsigned id, const u64 *a) {
    MessageQueue *q = &queues[running];
    u64 timer = ~0ul;
    if (id == ApiGetQueueStatus || id == ApiGetInputState) {
        u32 mask = a[0];
        if (id == ApiGetQueueStatus && (mask & ~QsSupported))
            return error(1004);
        u32 present = queue_types(q, session_start + uptime_ns(), &timer);
        if (id == ApiGetInputState)
            return !!(present & (QsKey | QsButton));
        u32 result = ((present & mask) << 16) | (q->changed & mask);
        q->changed &= ~mask;
        return result;
    }
    int simple = id == ApiWaitMessage;
    int ex = id == ApiMsgWaitForMultipleObjectsEx;
    unsigned n = simple ? 0 : (u32)a[0];
    u32 ms = simple ? 0xffffffffu : (u32)a[ex ? 2 : 3];
    u32 flags = simple ? 0 : ex ? (u32)a[4] : !!(u32)a[2];
    u32 mask = simple ? QsSupported : (u32)a[ex ? 3 : 4];
    if (n >= WaitLimit || (flags & ~(MwAll | MwAlertable | MwAvailable | 8)) ||
        (mask & ~QsSupported)) {
        last_error = 87;
        return WaitFailed;
    }
    int all = !!(flags & MwAll);
    int alertable = !!(flags & MwAlertable);
    MessageWait *w = &message_waits[running];
    int retry = w->retry;
    w->retry = 0;
    // Successful object waits have already consumed the signal. Timer
    // and input wakeups must recheck the queue at the original API gate.
    if (retry && w->result != WaitTimedOut)
        return w->result == WaitIoCompletion ? alert_apc() : w->result;
    u64 now = session_start + uptime_ns();
    u64 end = retry ? w->end : ms == 0xffffffffu ? ~0ul : now + ms * 1000000ul;
    u32 present = queue_types(q, now, &timer);
    int ready = !!(mask & ((flags & MwAvailable) ? present : q->changed));
    // A matching new message takes priority over a signaled object
    // or queued APC. Do not consume either on this path.
    if (ready && (!n || !all))
        return simple ? 1 : n;
    int apc = has_apc(alertable);
    int registered = 0;
    if (n) {
        // For wait-all a missing queue condition prevents every object
        // acquisition, including an otherwise ready auto-reset event.
        int wait_mode = apc                            ? InterruptSet
                        : all && !ready                ? ValidateSet
                        : now < end && (all || !ready) ? RetainSet
                                                       : 0;
        u32 result = try_wait(n, 1, a[1], all, wait_mode, 0);
        if (result == WaitIoCompletion)
            return alert_apc();
        if (result != WaitTimedOut)
            return result;
        registered = wait_mode == RetainSet;
    } else if (apc)
        return alert_apc();
    if (now >= end)
        return WaitTimedOut;
    if (nesting || in_callback)
        fail("blocking queue wait in callback", id);
    w->end = end;
    w->interest = ready ? 0 : mask;
    u64 wait = MSG_WAIT_BASE + running;
    if (registered)
        wait |= MsgObjects;
    if (flags & MwAvailable)
        wait |= MsgAvailable;
    if (window.hwnd && window.owner == running)
        wait |= (u64)w->interest << MsgShift;
    if ((w->interest & QsTimer) && timer < end)
        end = timer;
    threads[running].alertable = alertable;
    return block_deadline(wait, 0, end, 0);
}
