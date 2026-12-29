// These locks are process-local. The interpreter cannot be preempted
// halfway through release-and-sleep or through a wakeup and lock transfer.
#define LOCAL_WAIT 0xfffffffffffff004ul
enum { GuardLimit = 512, GuardBuckets = 256, CritBytes = 40, TimeoutError = 1460 };
typedef struct {
    u64 address;
    u32 depth, readers, spin;
    u16 next;
    u8 writer;
    u8 critical : 1, internal : 1;
} LocalGuard;
_Static_assert(sizeof(LocalGuard) == 24 && ThreadLimit <= 32, "lock layout");
_Static_assert(GuardLimit <= 65535 && !(GuardBuckets & (GuardBuckets - 1)), "lock index");
typedef struct {
    LocalGuard *guard;
    u64 condition, ticket;
    unsigned shared, expired, retry;
} LocalWait;
static LocalGuard guards[GuardLimit];
static LocalWait local_waits[ThreadLimit];
static u64 last_ticket;
static void local_object(u64 p, unsigned size) {
    if (!p || (p & 7) || p - VIEW_BASE < VIEW_SPAN)
        fail("private synchronization object", p);
    access_at(p, size, R | W);
}
// One-based indices keep an all-zero initial state. A waiting thread
// references its LocalGuard directly, so slots never move while live.
static u16 guard_heads[GuardBuckets], guard_free, guard_used;
static unsigned guard_bucket(u64 address) {
    return ((address >> 3) ^ (address >> 11) ^ (address >> 19)) & (GuardBuckets - 1);
}
static u16 *guard_link(u64 address) {
    u16 *link = &guard_heads[guard_bucket(address)];
    while (*link && guards[*link - 1].address != address)
        link = &guards[*link - 1].next;
    return link;
}
static void forget_guard(LocalGuard *g) {
    u16 *link = guard_link(g->address);
    if (!*link || g != &guards[*link - 1])
        fail("invalid lock slot", g->address);
    u16 slot = *link;
    *link = g->next;
    *g = (LocalGuard){.next = guard_free};
    guard_free = slot;
}
static LocalGuard *guard_for(u64 address, int critical, int create) {
    local_object(address, critical ? CritBytes : 8);
    u16 *link = guard_link(address);
    if (*link) {
        LocalGuard *g = &guards[*link - 1];
        if (critical != g->critical || create)
            fail("lock type or repeated initialization", address);
        return g;
    }
    if (!create && (critical || load(address, 8)))
        fail("uninitialized lock", address);
    if (guard_free) {
        *link = guard_free;
        guard_free = guards[guard_free - 1].next;
    } else if (guard_used < GuardLimit)
        *link = ++guard_used;
    else
        fail("process lock limit", GuardLimit);
    LocalGuard *g = &guards[*link - 1];
    *g = (LocalGuard){.address = address, .critical = critical};
    return g;
}
static int has_waiters(LocalGuard *g) {
    for (unsigned i = 0; i < thread_count; i++)
        if (local_waits[i].guard == g)
            return 1;
    return 0;
}
// Expose no host address. The public structure size and ordinary ownership
// fields are guest values. The opaque SRW word is zero whenever it is free.
static void publish_lock(LocalGuard *g) {
    if (g->internal)
        return;
    u64 p = g->address;
    if (g->critical) {
        save(p + 8, 4, g->writer ? 0 : 0xffffffffu);
        save(p + 12, 4, g->depth);
        save(p + 16, 8, g->writer ? thread_id(g->writer - 1) : 0);
    } else {
        unsigned count = 0;
        for (unsigned mask = g->readers; mask; mask >>= 1)
            count += mask & 1;
        save(p, 8, g->writer ? 1 : count ? 1 + 16 * count : 0);
        if (!g->writer && !g->readers && !has_waiters(g))
            forget_guard(g);
    }
}
static int try_guard(LocalGuard *g, unsigned index, int shared) {
    if (shared) {
        if (g->writer || g->readers & (1u << index))
            return 0;
        g->readers |= 1u << index;
    } else {
        if (g->readers || (g->writer && !(g->critical && g->writer == index + 1)))
            return 0;
        if (g->depth == 0x7fffffff)
            fail("critical section recursion", g->address);
        g->writer = index + 1;
        g->depth++;
    }
    publish_lock(g);
    return 1;
}
static void grant_lock(LocalGuard *g) {
    // Give a run of readers their shared claims in a single turn. Windows
    // does not prescribe FIFO fairness for ordinary lock acquisition.
    for (;;) {
        unsigned next = ThreadLimit;
        for (unsigned i = 0; i < thread_count; i++) {
            LocalWait *w = &local_waits[i];
            if (w->guard == g && !w->condition &&
                (next == ThreadLimit || w->ticket < local_waits[next].ticket))
                next = i;
        }
        if (next == ThreadLimit)
            return;
        LocalWait *w = &local_waits[next];
        if (!try_guard(g, next, w->shared))
            return;
        if (w->expired)
            save(TEB_AT(next) + 0x68, 4, TimeoutError);
        u64 first = threads[next].regs[0];
        resume_wait(&threads[next], !w->expired);
        if (w->retry)
            threads[next].regs[0] = first;
        *w = (LocalWait){0};
    }
}
static void drop_guard(LocalGuard *g, int shared) {
    if (shared) {
        if (!(g->readers & (1u << running)))
            fail("unowned shared lock", g->address);
        g->readers &= ~(1u << running);
    } else {
        if (g->writer != running + 1 || !g->depth)
            fail("unowned exclusive lock", g->address);
        if (!--g->depth)
            g->writer = 0;
    }
    publish_lock(g);
    grant_lock(g);
}
static u64 delay_guard(LocalGuard *g, int shared, u64 condition, u32 milliseconds) {
    if (nesting || in_callback)
        fail("blocking lock inside callback", g->address);
    if (!condition && (g->writer == running + 1 || (g->readers & (1u << running))))
        fail("recursive SRW lock or upgrade", g->address);
    local_waits[running] = (LocalWait){g, condition, ++last_ticket, shared, 0, 0};
    block_until(LOCAL_WAIT, 0, milliseconds);
    if (condition)
        drop_guard(g, shared);
    return 0;
}
static void reacquire_guard(unsigned i, int expired) {
    LocalWait *w = &local_waits[i];
    if (!w->guard || !w->condition || threads[i].waiting_on != LOCAL_WAIT)
        fail("condition wait state", i);
    w->expired = expired;
    w->condition = 0;
    w->ticket = ++last_ticket;
    threads[i].until = ~0ul;
    grant_lock(w->guard);
}
static void wake_condition(u64 p, int all) {
    for (;;) {
        unsigned next = ThreadLimit;
        for (unsigned i = 0; i < thread_count; i++)
            if (local_waits[i].condition == p &&
                (next == ThreadLimit || local_waits[i].ticket < local_waits[next].ticket))
                next = i;
        if (next == ThreadLimit)
            return;
        reacquire_guard(next, 0);
        if (!all)
            return;
    }
}
static u64 local_sync_api(unsigned id, const u64 *a) {
    u64 p = a[0];
    switch (id) {
    case ApiInitializeCriticalSection:
    case ApiInitializeCriticalSectionAndSpinCount:
    case ApiInitializeCriticalSectionEx: {
        u32 flags = id == ApiInitializeCriticalSectionEx ? a[2] : 0;
        if (flags & ~0x01000000u)
            return error(87);
        LocalGuard *g = guard_for(p, 1, 1);
        memset(access_at(p, CritBytes, W), 0, CritBytes);
        g->spin = id == ApiInitializeCriticalSection ? 0 : (u32)a[1] & 0x00ffffffu;
        if (flags)
            save(p, 8, ~0ul);
        save(p + 32, 8, g->spin);
        publish_lock(g);
        return 1;
    }
    case ApiSetCriticalSectionSpinCount: {
        LocalGuard *g = guard_for(p, 1, 0);
        u32 old = g->spin;
        g->spin = (u32)a[1] & 0x00ffffffu;
        save(p + 32, 8, g->spin);
        return old;
    }
    case ApiDeleteCriticalSection: {
        LocalGuard *g = guard_for(p, 1, 0);
        if (g->writer || has_waiters(g))
            fail("deleting busy critical section", p);
        forget_guard(g);
        memset(access_at(p, CritBytes, W), 0, CritBytes);
        return 0;
    }
    case ApiInitializeSRWLock:
    case ApiInitializeConditionVariable:
        local_object(p, 8);
        if (*guard_link(p))
            fail("busy lock initialization", p);
        for (unsigned i = 0; i < thread_count; i++)
            if (local_waits[i].condition == p)
                fail("busy condition initialization", p);
        save(p, 8, 0);
        return 0;
    case ApiWakeConditionVariable:
    case ApiWakeAllConditionVariable:
        local_object(p, 8);
        wake_condition(p, id == ApiWakeAllConditionVariable);
        return 0;
    case ApiSleepConditionVariableCS:
    case ApiSleepConditionVariableSRW: {
        int critical = id == ApiSleepConditionVariableCS;
        if (!critical && (u32)a[3] > 1)
            return error(87);
        local_object(p, 8);
        LocalGuard *g = guard_for(a[1], critical, 0);
        if (critical && g->depth != 1)
            fail("condition requires single critical section entry", a[1]);
        return delay_guard(g, !critical && (u32)a[3], p, a[2]);
    }
    case ApiLeaveCriticalSection:
    case ApiReleaseSRWLockExclusive:
    case ApiReleaseSRWLockShared:
        drop_guard(guard_for(p, id == ApiLeaveCriticalSection, 0), id == ApiReleaseSRWLockShared);
        return 0;
    case ApiEnterCriticalSection:
    case ApiTryEnterCriticalSection:
    case ApiAcquireSRWLockShared:
    case ApiTryAcquireSRWLockShared:
    case ApiAcquireSRWLockExclusive:
    case ApiTryAcquireSRWLockExclusive: {
        int critical = id == ApiEnterCriticalSection || id == ApiTryEnterCriticalSection;
        int shared = id == ApiAcquireSRWLockShared || id == ApiTryAcquireSRWLockShared;
        LocalGuard *g = guard_for(p, critical, 0);
        if (try_guard(g, running, shared))
            return 1;
        if (id == ApiTryEnterCriticalSection || id == ApiTryAcquireSRWLockShared ||
            id == ApiTryAcquireSRWLockExclusive)
            return 0;
        return delay_guard(g, shared, 0, 0xffffffffu);
    }
    default:
        fail("unsupported process lock", id);
    }
}
