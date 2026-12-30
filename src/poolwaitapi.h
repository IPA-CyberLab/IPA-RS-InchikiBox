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
                              .legacy = work->registered,
                              .wait_result = result}))
        fail("thread pool wait submission", last_error);
}
static int arm_registration(PoolWork *work);
static void take_pool_waits(void) {
    // Rearm only after collecting this batch. A counting semaphore, a
    // manual event or a zero interval may immediately satisfy a new wait.
    u32 rearm = 0;
    for (;;) {
        Message m = {.op = PoolWatchTake};
        if (!rpc(&m))
            fail("thread pool wait collection", m.error);
        if (m.a) {
            unsigned slot = m.a - 1;
            publish_pool_wait(slot, m.b);
            if (pool_objects[slot].repeat)
                rearm |= 1u << slot;
        }
        if (!m.c)
            break;
    }
    for (; rearm; rearm &= rearm - 1)
        if (!arm_registration(pool_objects + __builtin_ctz(rearm)))
            fail("registered wait rearm", last_error);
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
