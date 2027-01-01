// The station has fixed loopback addresses, routes and interfaces. Initial
// confirmations are synchronous. No Linux listener or change event is used.
// Each live registration owns at most one frame, even for AF_UNSPEC.
#define MIB_RETURN (GUARD_AUX + AuxiliaryGuards * GateStride)
typedef struct {
    u64 sp, return_pc, output;
    unsigned owner, parent, remaining, depth, apc;
} MibFrame;
static MibFrame mib_frames[PoolObjects];
static u32 mib_serial;
static u64 mib_cancel(u64 token) {
    for (unsigned i = 0; i < PoolObjects; ++i) {
        PoolWork *work = pool_objects + i;
        if (!work->mib_token || token != work->mib_token || work->closing)
            continue;
        // No public registration exists during initial confirmation.
        // This fixed topology has no asynchronous callback to drain.
        if (work->outstanding)
            return 87;
        work->closing = 1;
        pool_release(work);
        return 0;
    }
    return 87;
}
// Run in the main interpreter, not a recursive host call. The caller may
// wait, be preempted, or subscribe to another notification in its callback.
static void enter_mib_callback(PoolWork *work, const MibFrame *f) {
    if (arm) {
        reg[0] = work->context;
        reg[1] = 0;
        reg[2] = 3; // MibInitialNotification
        reg[30] = MIB_RETURN;
        reg[31] = f->sp - 16;
    } else {
        reg[1] = work->context;
        reg[2] = 0;
        reg[8] = 3;
        reg[4] = f->sp - 48; // Return address and x64 shadow space.
        save(reg[4], 8, MIB_RETURN);
    }
    pc = work->routine;
}
static void finish_mib_callback(void) {
    unsigned slot = mib_active[running] - 1;
    if (slot >= PoolObjects)
        fail("no IP Helper notification", pc);
    PoolWork *work = pool_objects + slot;
    MibFrame *f = mib_frames + slot;
    if (!work->mib_token || !work->associated || !f->remaining || f->owner != running ||
        f->depth != nesting || f->apc != apcs[running].depth ||
        reg[arm ? 31 : 4] != f->sp - (arm ? 16 : 40))
        fail("IP Helper notification return frame", slot);
    if (--f->remaining) {
        enter_mib_callback(work, f);
        return;
    }
    // Publish only once, after the final initial notification. Recheck
    // the guest address because the callback may have changed the mapping.
    save(f->output, 8, work->mib_token);
    last_error = load(TEB + 0x68, 4);
    reg[0] = 0;
    pc = f->return_pc;
    if (arm) {
        reg[30] = pc;
        reg[31] = f->sp;
    } else
        reg[4] = f->sp + 8;
    mib_active[running] = f->parent;
    *f = (MibFrame){0};
    work->associated = work->outstanding = 0;
    pool_release(work);
}
static u64 mib_subscribe(unsigned id, const u64 *a) {
    u16 family = a[0];
    if (!a[4])
        return 87;
    // Validate without overwriting an earlier subscription in this slot.
    (void)access_at(a[4], 8, W);
    unsigned error = 0;
    if ((family && family != 2 && family != 23) || !a[1] || (arm && (a[1] & 3)))
        error = 87;
    else if (!image_fetch(a[1], arm ? 4 : 1))
        error = 50;
    else if (mib_serial == 0xffff)
        error = 8;
    PoolWork *work = error ? 0 : new_pool_object(a[1], a[2]);
    if (!work) {
        save(a[4], 8, 0);
        return error ? error : 8;
    }
    // A cancelled subscription must not alias the next allocation even
    // when a released pool slot and its heap address are both reused.
    work->mib_token = 0x2f000000u | (++mib_serial << 4) | process_slot();
    work->mib_kind = id;
    work->mib_family = family;
    if (!(u8)a[3]) {
        save(a[4], 8, work->mib_token);
    } else {
        u64 sp = reg[arm ? 31 : 4], base = STACK_AT(running);
        if (sp < base + 48 || sp > base + stack_bytes(running))
            fail("IP Helper notification stack", sp);
        unsigned slot = work - pool_objects;
        MibFrame *f = mib_frames + slot;
        *f = (MibFrame){.sp = sp,
                        .return_pc = arm ? reg[30] : load(sp, 8),
                        .output = a[4],
                        .owner = running,
                        .parent = mib_active[running],
                        .remaining = family ? 1u : 2u,
                        .depth = nesting,
                        .apc = apcs[running].depth};
        mib_active[running] = slot + 1;
        work->outstanding = work->associated = 1;
        enter_mib_callback(work, f);
    }
    return 0;
}
