// One-shot thread pool waits. The private pipe fixes the owner. A slot
// holds an object reference, never a handle supplied by another worker,
// and no TP_WAIT, context or routine address is transmitted.
typedef struct PoolWatch {
    struct PoolWatch *next;
    SyncObject *target;
    u64 until, sequence;
    unsigned owner, slot, result;
} PoolWatch;
#pragma clang section bss = "ib_station"
static PoolWatch pool_watches[Clients][PoolWaitSlots];
#pragma clang section bss = ""
static u32 pool_listening[Clients], pool_ready[Clients];
static u64 pool_alarm[Clients], pool_sequence;
static u64 (*watch_clock)(void);
static void pool_unlink(PoolWatch *w) {
    SyncObject *o = w->target;
    if (!o)
        return;
    PoolWatch **link = &o->watches;
    while (*link != w)
        link = &(*link)->next;
    *link = w->next;
    w->next = 0;
    w->target = 0;
    pool_listening[w->owner] &= ~(1u << w->slot);
    if (!--o->refs && o->kind == OpenTimer)
        disarm_waitable(o);
}
static void pool_latch(PoolWatch *w, u32 status) {
    SyncObject *o = w->target;
    if (!status && !o->manual)
        o->signaled--;
    pool_unlink(w);
    w->result = status;
    w->sequence = ++pool_sequence;
    pool_ready[w->owner] |= 1u << w->slot;
}
static void signal_pool_watches(SyncObject *o) {
    // The first auto-reset or semaphore waiter claims the signal.
    // An expired registration is removed without consuming a signal.
    u64 now = o->kind == OpenTimer ? o->due : 0;
    while (o->watches && o->signaled) {
        PoolWatch *w = o->watches;
        if (!now && w->until != ~0ul)
            now = watch_clock();
        pool_latch(w, w->until < now ? WaitTimedOut : 0);
    }
}
static int pool_deadlines(unsigned owner, u64 now, u64 *limit) {
    for (u32 bits = pool_listening[owner]; bits; bits &= bits - 1) {
        PoolWatch *w = pool_watches[owner] + __builtin_ctz(bits);
        if (w->until <= now) {
            pool_latch(w, WaitTimedOut);
            continue;
        }
        if (w->until < *limit)
            *limit = w->until;
        SyncObject *o = w->target;
        if (o->kind == OpenTimer && o->due && o->due < *limit)
            *limit = o->due;
    }
    if (pool_ready[owner])
        return PoolWaitReady;
    if (pool_alarm[owner]) {
        if (pool_alarm[owner] <= now)
            return PoolTimerReady;
        if (pool_alarm[owner] < *limit)
            *limit = pool_alarm[owner];
    }
    return 0;
}
static void clear_pool_watches(unsigned owner) {
    for (u32 bits = pool_listening[owner]; bits; bits &= bits - 1)
        pool_unlink(pool_watches[owner] + __builtin_ctz(bits));
    pool_ready[owner] = 0;
    pool_alarm[owner] = 0;
    memset(pool_watches[owner], 0, sizeof(pool_watches[owner]));
}
static u32 pool_watch_request(unsigned owner, Message *m, u64 (*clock)(void)) {
    u64 h = m->value;
    m->value = 0;
    if (m->n || m->inherit) {
        m->n = 0;
        return 87;
    }
    if (m->op == PoolDeadline) {
        if (m->a || m->b || m->c || h == ~0ul)
            return 87;
        pool_alarm[owner] = h;
        m->value = 1;
        return 0;
    }
    if (m->op == PoolWatchDrop || m->op == PoolCheckEvent) {
        // Validate the optional completion event on this channel before
        // touching the registration. Its owner keeps it open until signalled.
        if (m->a >= PoolWaitSlots || m->b || m->c)
            return 87;
        if (h) {
            Handle *notify = lookup(owner, h);
            if (!notify || !notify->sync || notify->sync->kind != OpenEvent)
                return 6;
            if (!(notify->rights & CanChange))
                return 5;
        }
        if (m->op == PoolCheckEvent) {
            if (m->a || !h)
                return 87;
            m->value = 1;
            return 0;
        }
        h = 0;
    } else if (m->op == PoolWatchBind) {
        if (m->a >= PoolWaitSlots || (!h && (m->b || m->c)))
            return 87;
    } else if (m->op != PoolWatchTake || h || m->a || m->b || m->c)
        return 87;
    watch_clock = clock;
    u64 now = clock(), limit = ~0ul;
    if (armed_timers)
        expire_timers(now);
    pool_deadlines(owner, now, &limit);
    if (m->op == PoolWatchTake) {
        u32 ready = pool_ready[owner];
        if (ready) {
            unsigned slot = __builtin_ctz(ready);
            for (u32 bits = ready; bits; bits &= bits - 1) {
                unsigned i = __builtin_ctz(bits);
                if (pool_watches[owner][i].sequence < pool_watches[owner][slot].sequence)
                    slot = i;
            }
            PoolWatch *w = &pool_watches[owner][slot];
            m->a = slot + 1;
            m->b = w->result;
            pool_ready[owner] &= ~(1u << slot);
            m->c = !!pool_ready[owner];
            *w = (PoolWatch){0};
        }
    } else {
        unsigned slot = m->a;
        u64 until = ((u64)m->c << 32) | m->b;
        SyncObject *o = 0;
        if (h) {
            Handle *source = lookup(owner, h);
            u32 status = wait_access(source);
            if (status)
                return status;
            o = source->sync;
            if (!o || (o->kind != OpenEvent && o->kind != OpenSemaphore && o->kind != OpenTimer))
                return 50;
        }
        PoolWatch *w = &pool_watches[owner][slot];
        // Preserve an already completed wait across rearm and close.
        m->a = !!w->target;
        m->b = (pool_ready[owner] & (1u << slot)) ? 1 + w->result : 0;
        pool_ready[owner] &= ~(1u << slot);
        pool_unlink(w);
        *w = (PoolWatch){0};
        if (o) {
            *w = (PoolWatch){.target = o, .until = until, .owner = owner, .slot = slot};
            PoolWatch **link = &o->watches;
            while (*link)
                link = &(*link)->next;
            *link = w;
            o->refs++;
            pool_listening[owner] |= 1u << slot;
            if (o->signaled)
                pool_latch(w, 0);
            else if (until <= now)
                pool_latch(w, WaitTimedOut);
        }
        m->c = !!pool_ready[owner];
    }
    m->value = 1;
    return 0;
}
