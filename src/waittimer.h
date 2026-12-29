// Waitable timers share the existing named synchronization namespace.
// Only a broker-owned monotonic deadline can wake a client. Idle periodic
// timers are advanced lazily, without waking ppoll at every interval.
_Static_assert(SyncCount <= 32, "active timer mask");
static u32 armed_timers;
static void disarm_waitable(SyncObject *o) {
    armed_timers &= ~(1u << (o - objects));
    o->due = o->period = 0;
}
static void expire_timers(u64 now) {
    for (u32 todo = armed_timers; todo; todo &= todo - 1) {
        unsigned slot = __builtin_ctz(todo);
        SyncObject *o = objects + slot;
        if (now < o->due)
            continue;
        signal_wait_target(o);
        if (!o->period) {
            disarm_waitable(o);
            continue;
        }
        // Coalesce missed periods. A synchronization timer holds at
        // most one signal and retains the original cadence.
        u64 remaining = o->period - (now - o->due) % o->period;
        if (remaining > ~0ul - now)
            disarm_waitable(o);
        else
            o->due = now + remaining;
    }
}
static u32 change_waitable(unsigned owner, Message *m, u64 now, u64 utc) {
    Handle *h = lookup(owner, m->value);
    unsigned n = m->n;
    m->n = m->value = 0;
    if (n || m->inherit > 1 || (m->op != ArmTimer && m->op != StopTimer))
        return 87;
    if (!h || !h->sync || h->sync->kind != OpenTimer)
        return 6;
    if (!(h->rights & CanChange))
        return 5;
    SyncObject *o = h->sync;
    if (m->op == StopTimer) {
        if (m->a || m->b || m->c || m->inherit)
            return 87;
        // Preserve a signal acquired before cancellation.
        expire_timers(now);
        disarm_waitable(o);
    } else {
        if (m->a > 0x7fffffffu)
            return 87;
        u64 due = ((u64)m->c << 32) | m->b;
        u64 ticks = due >> 63 ? 0ul - due : due > utc ? due - utc : 0;
        if (ticks > (~0ul - now) / 100)
            return 87;
        o->period = (u64)m->a * 1000000;
        o->due = now + 100 * ticks;
        o->signaled = 0;
        armed_timers |= 1u << (o - objects);
        if (!ticks)
            expire_timers(now);
        // Win32 arms the timer but reports unavailable wake-from-sleep.
        if (m->inherit)
            m->error = 50;
    }
    m->value = 1;
    return 0;
}
static void timer_wait_limit(unsigned owner, unsigned thread, u64 *limit) {
    if (!armed_timers)
        return;
    WaitSet *set = &wait_sets[owner][thread];
    for (unsigned i = 0; i < set->n; i++) {
        Handle *h = lookup(owner, set->handles[i]);
        SyncObject *o = h ? h->sync : 0;
        if (o && o->kind == OpenTimer && !o->signaled && o->due && o->due < *limit)
            *limit = o->due;
    }
}
