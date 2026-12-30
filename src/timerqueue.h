// Element zero is the process default queue. An explicit queue is kept
// until every timer, including those already being deleted, has drained.
static TimerQueue timer_queues[PoolObjects + 1];
static TimerQueue *lookup_timer_queue(u64 handle) {
    if (!handle)
        return timer_queues;
    for (unsigned i = 1; i <= PoolObjects; i++)
        if (timer_queues[i].handle == handle && !timer_queues[i].closing)
            return timer_queues + i;
    return 0;
}
static u64 create_timer_queue(void) {
    for (unsigned i = 1; i <= PoolObjects; i++) {
        TimerQueue *q = timer_queues + i;
        if (q->handle)
            continue;
        Block *storage = allocate(32, WorkAllocation);
        if (!storage)
            break;
        q->handle = storage->handle;
        return q->handle;
    }
    return error(8);
}
static void finish_timer_queue(TimerQueue *q) {
    if (q->completion && !sync_api(ApiSetEvent, (u64[]){q->completion, 0, 0, 0}))
        fail("timer queue completion event", last_error);
    if (q->waiter)
        resume_wait(threads + q->waiter - 1, 1);
    Block *storage = by_handle(q->handle);
    if (!storage || storage->kind != WorkAllocation)
        fail("lost timer queue allocation", q->handle);
    discard(storage);
    *q = (TimerQueue){0};
}
static void timer_queue_drop(TimerQueue *q) {
    if (!q->members)
        fail("timer queue reference count", q->handle);
    if (!--q->members && q->closing)
        finish_timer_queue(q);
}
static u64 schedule_queue_timer(PoolWork *timer, u32 due, u32 period) {
    u64 now = pool_now(), delay = (u64)due * 1000000;
    timer->due = delay > ~1ul - now ? ~1ul : now + delay;
    timer->period = (u64)period * 1000000;
    refresh_pool_clock();
    yield_thread = 1;
    return 1;
}
static u64 new_queue_timer(const u64 *a) {
    TimerQueue *q = lookup_timer_queue(a[1]);
    if (!q)
        return error(6);
    u32 flags = a[6];
    if (!a[0] || !a[2] || (arm && (a[2] & 3)) || ((flags & 8) && (u32)a[5]))
        return error(87);
    // No timer-thread APC execution or caller token transfer.
    if (flags & ~(1u | 8u | 16u | 128u) || !image_fetch(a[2], arm ? 4 : 1))
        return error(50);
    access_at(a[0], 8, W);
    PoolWork *timer = new_pool_object(a[2], a[3]);
    if (!timer)
        return error(8);
    timer->queue = q;
    timer->repeat = !(flags & 8);
    q->members++;
    save(a[0], 8, timer->handle);
    return schedule_queue_timer(timer, a[4], a[5]);
}
static u64 close_queue_timers(TimerQueue *q, PoolWork *single, u64 completion) {
    int join = completion == ~0ul;
    PoolWork *active = pool_runs[running].item.work;
    if (join && (nesting || (active && (single ? active == single : active->queue == q))))
        return error(1131);
    if (completion && !join) {
        Message check = {.op = PoolCheckEvent, .value = completion};
        if (!rpc(&check))
            return 0;
    }
    // Keep already submitted callbacks. Only remove future deadlines.
    // Arm the queue completion after the batch so a final synchronous
    // release cannot dispose of the queue while we are still walking it.
    for (unsigned i = 0; i < PoolObjects; i++) {
        PoolWork *timer = pool_objects + i;
        if (timer->queue != q || timer->closing || (single && timer != single))
            continue;
        timer->closing = 1;
        timer->due = timer->period = 0;
        if (single && !join)
            timer->completion = completion;
        pool_release(timer);
    }
    refresh_pool_clock();
    if (single) {
        if (!single->outstanding)
            return 1;
        if (!join)
            return error(997);
        single->waiters |= 1u << running;
    } else {
        q->closing = 1;
        q->completion = join ? 0 : completion;
        if (!q->members) {
            finish_timer_queue(q);
            return 1;
        }
        if (!join)
            return error(997);
        q->waiter = running + 1;
    }
    return block_deadline(LOCAL_WAIT, 0, ~0ul, 0);
}
static u64 timer_queue_api(unsigned id, const u64 *a) {
    if (id == ApiCreateTimerQueue)
        return create_timer_queue();
    if (id == ApiCreateTimerQueueTimer)
        return new_queue_timer(a);
    TimerQueue *q = lookup_timer_queue(a[0]);
    int group = id == ApiDeleteTimerQueue || id == ApiDeleteTimerQueueEx;
    if (!q || (group && !a[0]))
        return error(6);
    if (pool_clock.due)
        expire_pool_timers();
    if (group)
        return close_queue_timers(q, 0, id == ApiDeleteTimerQueueEx ? a[1] : 0);
    for (unsigned i = 0; i < PoolObjects; i++) {
        PoolWork *timer = pool_objects + i;
        if (timer->queue != q || timer->closing || timer->handle != a[1])
            continue;
        if (id == ApiChangeTimerQueueTimer) {
            if (!timer->due || (!timer->repeat && (u32)a[3]))
                return error(87);
            return schedule_queue_timer(timer, a[2], a[3]);
        }
        return close_queue_timers(q, timer, a[2]);
    }
    return error(6);
}
