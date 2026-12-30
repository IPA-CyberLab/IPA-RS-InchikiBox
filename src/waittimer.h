// Waitable timers share the existing named synchronization namespace.
// Only a broker-owned monotonic deadline can wake a client. Idle periodic
// timers are advanced lazily, without waking ppoll at every interval.
_Static_assert(SyncCount <= 32, "active timer mask");
static u32 armed_timers;
// A named timer can be changed by another client. Track the issuing
// thread separately from handles and keep a delivery cancellable until
// that worker actually starts its APC. No callback address or argument
// crosses a process boundary.
typedef struct {
    u64 origin, fired;
    unsigned destination, thread;
} TimerNotice;
static TimerNotice timer_notices[SyncCount];
static u32 timer_bound[Clients], timer_pending, timer_reported;
static void forget_timer_notice(unsigned slot) {
    TimerNotice *n = timer_notices + slot;
    if (!n->destination)
        return;
    u32 keep = ~(1u << slot);
    timer_bound[n->destination - 1] &= keep;
    timer_pending &= keep;
    timer_reported &= keep;
    *n = (TimerNotice){0};
}
static void stop_deadline(SyncObject *o) {
    armed_timers &= ~(1u << (o - objects));
    o->due = o->period = 0;
}
static void disarm_waitable(SyncObject *o) {
    stop_deadline(o);
    forget_timer_notice(o - objects);
}
static void retire_timer_notices(unsigned owner, unsigned thread) {
    for (u32 mask = timer_bound[owner]; mask; mask &= mask - 1) {
        unsigned slot = __builtin_ctz(mask);
        if (timer_notices[slot].thread == thread)
            disarm_waitable(objects + slot);
    }
}
static int timer_notice_wait(unsigned owner, u64 *limit) {
    if (timer_bound[owner] & timer_pending & ~timer_reported)
        return 1;
    // A blocked thread must wake even when the timer object is not in
    // its wait set. A pending periodic APC needs no further wakeups.
    u32 waiting = timer_bound[owner] & armed_timers & ~timer_pending;
    for (; waiting; waiting &= waiting - 1) {
        u64 due = objects[__builtin_ctz(waiting)].due;
        if (due < *limit)
            *limit = due;
    }
    return 0;
}
static void expire_timers(u64 now) {
    for (u32 todo = armed_timers; todo; todo &= todo - 1) {
        unsigned slot = __builtin_ctz(todo);
        SyncObject *o = objects + slot;
        if (now < o->due)
            continue;
        TimerNotice *notice = timer_notices + slot;
        if (notice->destination && !(timer_pending & (1u << slot))) {
            timer_pending |= 1u << slot;
            notice->fired = o->due;
        }
        signal_wait_target(o);
        if (!o->period) {
            stop_deadline(o);
            continue;
        }
        // Coalesce missed periods. A synchronization timer holds at
        // most one signal and retains the original cadence.
        u64 remaining = o->period - (now - o->due) % o->period;
        if (remaining > ~0ul - now)
            stop_deadline(o);
        else
            o->due = now + remaining;
    }
}
static void receive_timer_notice(unsigned owner, Message *m) {
    unsigned ack = m->a;
    if (ack > SyncCount || m->n || m->value || m->b || m->c || m->inherit) {
        m->n = m->value = 0;
        m->error = 87;
        return;
    }
    if (ack) {
        u32 bit = 1u << (ack - 1);
        // A successful acknowledgement is the dispatch boundary.
        // A close, reset or cancel by a peer may have won the race.
        if (bit & timer_bound[owner] & timer_reported) {
            timer_pending &= ~bit;
            timer_reported &= ~bit;
            if (!(bit & armed_timers))
                forget_timer_notice(ack - 1);
            m->value = 1;
        }
    } else {
        u32 ready = timer_bound[owner] & timer_pending & ~timer_reported;
        m->value = 1;
        if (ready) {
            unsigned slot = __builtin_ctz(ready);
            for (u32 mask = ready; mask; mask &= mask - 1) {
                unsigned i = __builtin_ctz(mask);
                if (timer_notices[i].fired < timer_notices[slot].fired)
                    slot = i;
            }
            u32 bit = 1u << slot;
            TimerNotice *n = timer_notices + slot;
            m->value = n->origin + n->fired / 100;
            m->b = slot + 1;
            m->c = !!(ready & ~bit);
            timer_reported |= bit;
        }
    }
    m->a = timer_bound[owner];
}
static u32 change_waitable(unsigned owner, Message *m, u64 now, u64 utc) {
    Handle *h = lookup(owner, m->value);
    unsigned n = m->n;
    m->n = m->value = 0;
    unsigned replace = m->inherit & TimerReplaceOnly;
    unsigned thread = (m->inherit & ~TimerReplaceOnly) >> 1;
    if (n || thread > ThreadLimit || (replace && !thread) ||
        (m->op != ArmTimer && m->op != StopTimer))
        return 87;
    if (!h || !h->sync || h->sync->kind != OpenTimer)
        return 6;
    if (!(h->rights & CanChange))
        return 5;
    SyncObject *o = h->sync;
    unsigned slot = o - objects;
    // At the APC quota only the same issuing thread can reuse its
    // existing reservation. Validate this on the object, never the
    // numeric handle, so aliases work and new timers stay unchanged.
    if (replace &&
        (timer_notices[slot].destination != owner + 1 || timer_notices[slot].thread != thread - 1))
        return 8;
    unsigned notify = thread || (timer_bound[owner] & (1u << slot));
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
        forget_timer_notice(slot);
        if (thread) {
            timer_bound[owner] |= 1u << slot;
            timer_notices[slot] = (TimerNotice){
                .origin = utc - now / 100, .destination = owner + 1, .thread = thread - 1};
        }
        o->period = (u64)m->a * 1000000;
        o->due = now + 100 * ticks;
        o->signaled = 0;
        armed_timers |= 1u << (o - objects);
        if (!ticks)
            expire_timers(now);
        // Win32 arms the timer but reports unavailable wake-from-sleep.
        if (m->inherit & 1)
            m->error = 50;
    }
    m->a = notify ? slot + 1 : 0;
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
