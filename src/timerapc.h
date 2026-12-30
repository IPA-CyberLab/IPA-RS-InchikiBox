// The broker numbers timer objects in this session. Targets and arguments
// stay private to the issuing PE and never travel with the object handle.
typedef struct {
    u64 callback, argument;
    unsigned thread, queued;
} LocalTimerApc;
static LocalTimerApc local_timer_apcs[SyncCount];
static void drop_timer_apc(unsigned slot) {
    LocalTimerApc *t = local_timer_apcs + slot;
    ApcQueue *q = &apcs[t->thread];
    if (t->queued) {
        unsigned i = 0;
        while (i < q->count && q->timer[(q->head + i) % ApcLimit] != slot + 1)
            i++;
        if (i == q->count)
            fail("missing timer callback", slot);
        // Preserve the FIFO order of unrelated user and I/O callbacks.
        for (; i + 1 < q->count; i++) {
            unsigned k = (q->head + i) % ApcLimit, next = (k + 1) % ApcLimit;
            q->pending[k] = q->pending[next];
            q->timer[k] = q->timer[next];
        }
        if (!--q->count)
            q->deliver = 0;
    } else {
        if (!q->reserved)
            fail("missing timer callback reservation", slot);
        q->reserved--;
    }
    timer_waiting &= ~(1u << slot);
    *t = (LocalTimerApc){0};
}
static void reap_timer_apcs(u32 live) {
    for (u32 mask = timer_waiting & ~live; mask; mask &= mask - 1)
        drop_timer_apc(__builtin_ctz(mask));
}
static void timer_exit_thread(unsigned thread) {
    for (u32 mask = timer_waiting; mask; mask &= mask - 1) {
        unsigned i = __builtin_ctz(mask);
        if (local_timer_apcs[i].thread == thread)
            drop_timer_apc(i);
    }
}
static void link_timer_apc(unsigned id, u64 callback, u64 argument) {
    if (!id || id > SyncCount)
        fail("timer callback slot", id);
    unsigned slot = id - 1;
    if (timer_waiting & (1u << slot))
        drop_timer_apc(slot);
    if (!callback)
        return;
    local_timer_apcs[slot] =
        (LocalTimerApc){.callback = callback, .argument = argument, .thread = running};
    timer_waiting |= 1u << slot;
    apcs[running].reserved++;
}
static void collect_timer_apcs(void) {
    u32 saved = last_error;
    for (;;) {
        Message m = {.op = TimerReceive};
        u64 stamp = rpc(&m);
        if (!stamp || m.n || m.b > SyncCount || (m.a & ~timer_waiting))
            fail("timer callback list", m.a);
        reap_timer_apcs(m.a);
        if (!m.b)
            break;
        unsigned slot = m.b - 1;
        LocalTimerApc *t = local_timer_apcs + slot;
        ApcQueue *q = &apcs[t->thread];
        if (!(timer_waiting & (1u << slot)) || t->queued || !q->reserved)
            fail("unexpected timer callback", slot);
        t->queued = 1;
        q->reserved--;
        unsigned tail = (q->head + q->count) % ApcLimit;
        append_apc(q, (UserApc){t->callback, t->argument, (u32)stamp, stamp >> 32});
        q->timer[tail] = m.b;
        wake_apc(t->thread);
        if (!m.c)
            break;
    }
    last_error = saved;
}
// The queue head is removed by start_apc. Keep a reservation only for
// the next period of a timer that is still active on this same worker.
static int dispatch_timer_apc(unsigned id) {
    unsigned slot = id - 1;
    LocalTimerApc *t = local_timer_apcs + slot;
    if (!(timer_waiting & (1u << slot)) || !t->queued || t->thread != running)
        fail("timer callback ownership", id);
    Message m = {.op = TimerReceive, .a = id};
    u32 saved = last_error;
    u64 ok = rpc(&m);
    last_error = saved;
    if (ok && (m.a & (1u << slot))) {
        t->queued = 0;
        apcs[running].reserved++;
    } else {
        timer_waiting &= ~(1u << slot);
        *t = (LocalTimerApc){0};
    }
    return ok != 0;
}
