// Only the local work table can translate a completion to a callback.
// The fourth argument on Windows is a DWORD (x64 R9 or ARM64 W3).
static void publish_pool_wait(unsigned slot, u32 result) {
    if (slot >= PoolObjects || !(pool_clock.waits & (1u << slot)) ||
        (result && result != WaitTimedOut))
        fail("unexpected thread pool wait", slot);
    PoolWork *work = pool_objects + slot;
    if (!work->handle || !work->watch || work->closing)
        fail("stale thread pool wait", slot);
    pool_clock.waits &= ~(1u << slot);
    if (!pool_post((PoolItem){.work = work,
                              .routine = work->routine,
                              .context = work->context,
                              .wait_result = result}))
        fail("thread pool wait submission", last_error);
}
static void take_pool_waits(void) {
    for (;;) {
        Message m = {.op = PoolWatchTake};
        if (!rpc(&m))
            fail("thread pool wait collection", m.error);
        if (m.a)
            publish_pool_wait(m.a - 1, m.b);
        if (!m.c)
            return;
    }
}
static u64 set_pool_wait(PoolWork *work, u64 handle, u64 timeout) {
    unsigned slot = work - pool_objects;
    u64 until = !handle ? 0 : timeout ? pool_until(load(timeout, 8)) : ~0ul;
    Message m = {
        .op = PoolWatchBind, .value = handle, .a = slot, .b = (u32)until, .c = until >> 32};
    if (!rpc(&m))
        fail("thread pool wait registration", m.error);
    if (m.b)
        publish_pool_wait(slot, m.b - 1);
    pool_clock.waits &= ~(1u << slot);
    if (handle) {
        pool_clock.waits |= 1u << slot;
        pool_clock.collect = take_pool_waits;
    }
    if (m.c)
        take_pool_waits();
    return m.a;
}
