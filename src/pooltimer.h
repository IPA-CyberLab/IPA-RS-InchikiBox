// Thread pool timers publish work, not an APC or a waitable object.
// Keep IsThreadpoolTimerSet separate from a one-shot's live deadline.
static void expire_pool_timers(void);
static void refresh_pool_clock(void) {
    u64 first = 0;
    for (unsigned i = 0; i < PoolObjects; i++) {
        u64 due = pool_objects[i].due;
        if (due && (!first || due < first))
            first = due;
    }
    if (first != pool_clock.due) {
        Message m = {.op = PoolDeadline, .value = first};
        if (!rpc(&m))
            fail("pool timer deadline", m.error);
    }
    pool_clock.due = first;
    pool_clock.expire = first ? expire_pool_timers : 0;
}
static u64 pool_now(void) {
    Message now = {.op = Timestamp};
    return rpc(&now);
}
static void expire_pool_timers(void) {
    u64 now = pool_now();
    while (pool_clock.due && pool_clock.due <= now) {
        u64 first = pool_clock.due;
        for (unsigned i = 0; i < PoolObjects; i++) {
            PoolWork *timer = pool_objects + i;
            if (timer->due != first)
                continue;
            u64 period = timer->period;
            timer->due = period && period <= ~1ul - first ? first + period : 0;
            if (!pool_post((PoolItem){.work = timer,
                                      .routine = timer->routine,
                                      .context = timer->context,
                                      .legacy = timer->queue != 0,
                                      .wait_result = timer->queue ? WaitTimedOut : 0}))
                fail("thread pool timer submission", last_error);
        }
        refresh_pool_clock();
    }
}
static u64 pool_until(u64 value) {
    u64 ticks;
    if (value >> 63)
        ticks = 0ul - value;
    else {
        u64 utc = wall_ticks(0);
        ticks = value > utc ? value - utc : 0;
    }
    u64 now = pool_now();
    return ticks > (~1ul - now) / 100 ? ~1ul : now + ticks * 100;
}
static u64 set_pool_timer(PoolWork *timer, const u64 *a) {
    int canceled = timer->due != 0;
    timer->timer_set = a[1] != 0;
    timer->due = timer->period = 0;
    if (a[1]) {
        // A nonzero window allows a delay but does not require one.
        timer->due = pool_until(load(a[1], 8));
        timer->period = (u64)(u32)a[2] * 1000000;
    }
    refresh_pool_clock();
    if (timer->due)
        yield_thread = 1;
    return canceled;
}
