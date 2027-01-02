// A bounded empty-poll hint for an isolated, approved installer.
// Only the broker can write the cancellation word. An expired or changed
// request always returns to IPC. The hint never supplies a wait result.
#define TIMED_POLL_KEY (~0ul)
enum { TimedPollHint = 2, TimedPollRechecks = 7 };
static u64 poll_due;
static struct {
    u64 attempts, granted, scope, queues, format, deadline, other, unmapped;
} timed_poll_usage;
static void cancel_timed_poll(void) {
    if (poll_due) {
        __atomic_store_n(poll_permission, 0, __ATOMIC_RELEASE);
        poll_due = 0;
    }
}
static void check_timed_poll(u64 now, u64 *limit) {
    if (!poll_due)
        return;
    if (now >= poll_due || !isolated_scope(1))
        cancel_timed_poll();
    else if (poll_due < *limit)
        *limit = poll_due;
}
static unsigned timed_poll_hint(unsigned owner, const Message *m, u64 now) {
    ++timed_poll_usage.attempts;
    if (owner != 1) {
        ++timed_poll_usage.other;
        return 0;
    }
    if (!poll_permission) {
        ++timed_poll_usage.unmapped;
        return 0;
    }
    // On WaitBatch the union member is inherit, the compressed control
    // mask. It is not the relative timeout used by BeginWait/SignalWait.
    if (m->a != 1 || !m->b ||
        !m->n || m->n > 16 * ThreadLimit || m->n % 16) {
        ++timed_poll_usage.format;
        return 0;
    }
    if (m->c) {
        ++timed_poll_usage.queues;
        return 0;
    }
    if (!isolated_scope(owner)) {
        ++timed_poll_usage.scope;
        return 0;
    }
    u64 due = ~0ul;
    for (unsigned pos = 0; pos < m->n; pos += 16) {
        u64 id = decode(m->data + pos, 8);
        u64 until = decode(m->data + pos + 8, 8);
        if (id == CONTROL_WAIT && until == ~0ul)
            continue;
        if (id && id - WAIT_SET_BASE >= ThreadLimit && id - PORT_WAIT_BASE >= ThreadLimit) {
            ++timed_poll_usage.format;
            return 0;
        }
        if (until < due)
            due = until;
    }
    if (due == ~0ul || due <= now) {
        ++timed_poll_usage.deadline;
        return 0;
    }
    poll_due = due;
    __atomic_store_n(poll_permission, 1, __ATOMIC_RELEASE);
    ++timed_poll_usage.granted;
    return TimedPollHint;
}
// Compare every original ID and absolute deadline, before wire packing.
// Changes to runnable threads are checked separately by the scheduler.
static struct {
    unsigned bytes, queues, left;
    u8 records[ThreadLimit * 16];
} timed_probe;
static void remember_timed_probe(const Message *m) {
    timed_probe.left = 0;
    if (m->n > sizeof timed_probe.records || m->n % 16)
        return;
    timed_probe.bytes = m->n;
    timed_probe.queues = m->c;
    timed_probe.left = TimedPollRechecks;
    memcpy(timed_probe.records, m->data, m->n);
}
static int reuse_timed_probe(const Message *m) {
    if (!poll_permission || m->a != 1 || !timed_probe.left ||
        m->n != timed_probe.bytes || m->c != timed_probe.queues)
        return 0;
    for (unsigned j = 0; j < m->n; ++j)
        if (m->data[j] != timed_probe.records[j])
            return 0;
    if (!__atomic_load_n(poll_permission, __ATOMIC_ACQUIRE))
        return 0;
    --timed_probe.left;
    return 1;
}
