// Private topology: the single loopback interface, unicast addresses and
// routes are immutable for this session. Registration requests an optional
// initial confirmation, never a synthetic add/delete or a Linux event.
static u32 mib_serial;
static u64 mib_cancel(u64 token) {
    for (unsigned i = 0; i < PoolObjects; ++i) {
        PoolWork *work = pool_objects + i;
        if (!work->mib_token || token != work->mib_token || work->closing)
            continue;
        if (pool_runs[running].item.work == work || (nesting && work->outstanding))
            return 1131;
        work->closing = 1;
        // Remove callbacks which have not been assigned. Once assigned,
        // cancellation must not return while the guest still uses context.
        cancel_pool_work(work);
        if (work->associated) {
            work->waiters |= 1u << running;
            return block_deadline(LOCAL_WAIT, 0, ~0ul, 0);
        }
        return 0;
    }
    return 87;
}
static u64 mib_subscribe(unsigned id, const u64 *a) {
    u16 family = a[0];
    if (!a[4])
        return 87;
    save(a[4], 8, 0);
    if ((family && family != 2 && family != 23) || !a[1] || (arm && (a[1] & 3)))
        return 87;
    if (!image_fetch(a[1], arm ? 4 : 1))
        return 50;
    if (mib_serial == 0xffff)
        return 8;
    PoolWork *work = new_pool_object(a[1], a[2]);
    if (!work)
        return 8;
    // A cancelled subscription must not alias the next allocation even
    // when a released pool slot and its heap address are both reused.
    work->mib_token = 0x2f000000u | (++mib_serial << 4) | process_slot();
    work->mib_kind = id;
    work->mib_family = family;
    if ((u8)a[3] &&
        !pool_post((PoolItem){.work = work, .routine = a[1], .context = a[2], .wait_result = 3})) {
        work->closing = 1;
        pool_release(work);
        return 8;
    }
    save(a[4], 8, work->mib_token);
    return 0;
}
