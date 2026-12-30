// The legacy registration is distinct from TP_WAIT. Callbacks get the
// application's context and a BOOLEAN indicating timeout, with no instance.
static int arm_registration(PoolWork *work) {
    unsigned slot = work - pool_objects;
    u64 until = work->interval == 0xffffffffu ? ~0ul : pool_now() + work->interval * 1000000ul;
    Message m = {
        .op = PoolWatchBind, .a = slot, .value = work->source, .b = (u32)until, .c = until >> 32};
    if (!rpc(&m))
        return 0;
    if (m.a || m.b)
        fail("duplicate wait registration", slot);
    pool_clock.waits |= 1u << slot;
    pool_clock.collect = take_pool_waits;
    if (m.c)
        yield_thread = 1;
    return 1;
}
static u64 register_pool_wait(unsigned id, const u64 *args) {
    int out = id == ApiRegisterWaitForSingleObject;
    const u64 *a = args + out;
    if ((out && !args[0]) || !a[1] || (arm && (a[1] & 3)))
        return error(87);
    if (!a[0])
        return error(6);
    // Only worker dispatch: no token transfer or wait-thread execution.
    if ((u32)a[4] & ~(1u | 8u | 16u | 128u) || !image_fetch(a[1], arm ? 4 : 1))
        return error(50);
    if (out)
        access_at(args[0], 8, W);
    PoolWork *work = new_pool_object(a[1], a[2]);
    if (!work)
        return error(8);
    work->registered = work->watch = 1;
    work->source = a[0];
    work->interval = (u32)a[3];
    work->repeat = !(a[4] & 8);
    if (!arm_registration(work)) {
        work->closing = 1;
        pool_release(work);
        return 0;
    }
    if (!out)
        return work->handle;
    save(args[0], 8, work->handle);
    return 1;
}
static u64 unregister_pool_wait(u64 handle, u64 completion) {
    for (unsigned i = 0; i < PoolObjects; i++) {
        PoolWork *work = pool_objects + i;
        if (!work->registered || work->handle != handle || work->closing)
            continue;
        int join = completion == ~0ul;
        if (join && (nesting || pool_runs[running].item.work == work))
            return error(1131);
        Message m = {.op = PoolWatchDrop, .a = i, .value = join ? 0 : completion};
        if (!rpc(&m))
            return 0;
        // A callback that the broker already latched is still owed.
        if (m.b)
            publish_pool_wait(i, m.b - 1);
        pool_clock.waits &= ~(1u << i);
        work->closing = 1;
        work->completion = join ? 0 : completion;
        if (work->outstanding) {
            if (!join)
                return error(997);
            work->waiters |= 1u << running;
            return block_deadline(LOCAL_WAIT, 0, ~0ul, 0);
        }
        pool_release(work);
        return 1;
    }
    return error(6);
}
