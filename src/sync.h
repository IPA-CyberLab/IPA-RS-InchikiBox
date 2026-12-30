#include "encoding.h"
// A wait set lives in the broker and is identified by the client pipe and
// a thread slot. The worker cannot choose another client's identity.
enum {
    CanWait = 0x100000,
    WaitIoCompletion = 192,
    WaitTimedOut = 258,
    RetainSet = 1,
    InterruptSet = 2,
    ValidateSet = 4,
    WaitFailed = 0xffffffffu,
    ThreadToken = 0x80000000u
};
// Low three bits are a thread slot. Only queue interests are transmitted;
// all handles are validated in BeginWait and stay inside this channel.
enum {
    QsKey = 1,
    QsMove = 2,
    QsButton = 4,
    QsPost = 8,
    QsTimer = 16,
    QsPaint = 32,
    QsSend = 64,
    QsHotkey = 128,
    QsAllPost = 256,
    QsPosted = QsPost | QsAllPost,
    QsHardware = QsKey | QsMove | QsButton,
    QsSupported = 0x1dff,
    MsgObjects = 8,
    MsgAvailable = 16,
    MsgShift = 5,
    MwAll = 1,
    MwAlertable = 2,
    MwAvailable = 4
};
_Static_assert(ThreadLimit == 8, "queue wait slot");
#define MSG_WAIT_BASE 0xfffffffff3000000ul
static int message_wait_id(u64 id) {
    return id - MSG_WAIT_BASE < (0x2000ul << MsgShift);
}
#define WAIT_SET_BASE 0xfffffffff0000000ul
typedef struct {
    unsigned n, all;
    u32 handles[WaitLimit];
    u32 released; // one plus an already committed result, until the next poll
} WaitSet;
static WaitSet wait_sets[Clients][ThreadLimit];
static unsigned terminated[Clients];
#include "waittimer.h"
static unsigned holder_id(unsigned owner, unsigned thread) {
    return owner * ThreadLimit + thread + 1;
}
static void retire_thread(unsigned owner, unsigned thread) {
    retire_timer_notices(owner, thread);
    key_retire(owner, thread);
    pending_retire(owner, thread);
    port_retire(owner, thread);
    terminated[owner] |= 1u << thread;
    wait_sets[owner][thread].n = 0;
    for (unsigned i = 0; i < SyncCount; i++) {
        SyncObject *o = objects + i;
        if (o->refs && o->kind == OpenMutex && o->holder == holder_id(owner, thread)) {
            o->holder = o->depth = 0;
            o->abandoned = 1;
        }
    }
}
// Keep requests for restricted access distinct from the Win32 default,
// including an explicit zero access mask.
#define SyncAccess (1ul << 32)
static u32 open_sync(unsigned owner, Handle *handle, const Name *name, Message *m, u64 access) {
    int timer = m->op == OpenTimer || m->op == FindTimer;
    int existing = timer ? m->op == FindTimer : m->op >= FindEvent;
    unsigned kind = timer ? OpenTimer : existing ? m->op - FindEvent + OpenEvent : m->op;
    if (timer && (m->b || m->c || (!existing && (m->a & ~3u))))
        return 87;
    u32 mask = kind == OpenMutex ? 0x1f0001 : 0x1f0003;
    if (m->c >= ThreadLimit)
        return 87;
    if (existing && (!m->n || !m->a || (m->a & ~mask)))
        return 87;
    if (access) {
        if (existing || !(access & SyncAccess) || (access & ~(SyncAccess | mask)))
            return 87;
        mask = (u32)access;
    }
    if (!existing && kind == OpenSemaphore && (!m->b || m->b > 0x7fffffffu || m->a > m->b))
        return 87;
    SyncObject *free = 0;
    for (unsigned i = 0; i < SyncCount; i++) {
        SyncObject *o = objects + i;
        if (!o->refs)
            free = o;
        else if (m->n && same_name(name, &o->name)) {
            if (o->kind != kind)
                return 6;
            o->refs++;
            handle->sync = o;
            handle->rights = existing ? m->a : mask;
            if (!existing)
                m->error = 183;
            return 0;
        }
    }
    if (existing)
        return 2;
    if (!free)
        return 8;
    *free = (SyncObject){.name = *name, .kind = kind, .refs = 1};
    if (kind == OpenTimer) {
        free->manual = m->a & 1;
    } else if (kind == OpenEvent) {
        free->manual = !!m->a;
        free->signaled = !!m->b;
    } else if (kind == OpenSemaphore) {
        free->maximum = m->b;
        free->signaled = m->a;
    } else if (m->a) {
        free->holder = holder_id(owner, m->c);
        free->depth = 1;
    }
    handle->sync = free;
    handle->rights = mask;
    m->error = 0;
    return 0;
}
static void pulse_event(SyncObject *event);
static void sync_change(unsigned owner, Handle *h, Message *m) {
    SyncObject *o = h ? h->sync : 0;
    unsigned kind = m->op == UnlockMutex     ? OpenMutex
                    : m->op == PostSemaphore ? OpenSemaphore
                                             : OpenEvent;
    if (!o || o->kind != kind) {
        m->error = 6;
        return;
    }
    if (m->c >= ThreadLimit) {
        m->error = 87;
        return;
    }
    if (kind != OpenMutex && !(h->rights & CanChange)) {
        m->error = 5;
        return;
    }
    if (kind == OpenMutex) {
        if (o->holder != holder_id(owner, m->c)) {
            m->error = 288;
            return;
        }
        if (!--o->depth)
            o->holder = 0;
    } else if (kind == OpenSemaphore) {
        if (!m->a || m->a > 0x7fffffffu) {
            m->error = 87;
            return;
        }
        if (m->a > o->maximum - o->signaled) {
            m->error = 298;
            return;
        }
        m->b = o->signaled;
        o->signaled += m->a;
    } else if (m->op == Pulse) {
        pulse_event(o);
    } else if (m->op == Signal || m->op == Reset) {
        m->b = o->signaled;
        o->signaled = m->op == Signal;
    } else {
        m->error = 87;
        return;
    }
    if (o->signaled && o->waiting)
        queue_wait_packets(o);
    if (o->signaled && o->watches)
        signal_pool_watches(o);
    m->value = 1;
}
static u32 wait_access(const Handle *h) {
    if (!h)
        return 6;
    if (h->cursor && ((h->file && (!h->file->directory || h->cursor->overlapped)) || h->pipe))
        return (h->granted & CanWait) ? 0 : 5;
    if (!h->sync && !h->completion)
        return 6;
    return (h->rights & CanWait) ? 0 : 5;
}
#include "poolwatch.h"
// Validate every handle before changing any object. In particular, an
// unsuccessful wait-all must not consume even a single auto-reset event.
static u32 evaluate_set(unsigned owner, unsigned thread, u32 *error, int interrupted) {
    WaitSet *set = &wait_sets[owner][thread];
    if (!set->n || set->n > WaitLimit) {
        *error = 87;
        return WaitFailed;
    }
    SyncObject *list[WaitLimit];
    unsigned selected = WaitLimit, all_ready = 1, holder = holder_id(owner, thread);
    for (unsigned i = 0; i < set->n; i++) {
        u32 id = set->handles[i];
        unsigned ready;
        if (id - ThreadToken < ThreadLimit) {
            list[i] = 0;
            ready = terminated[owner] & (1u << (id - ThreadToken));
        } else if (net_number(id)) {
            FileCursor *cursor = net_cursor(owner, id);
            if (!cursor || !cursor->overlapped) {
                *error = 6;
                return WaitFailed;
            }
            list[i] = 0;
            ready = cursor->completed;
        } else {
            Handle *h = lookup(owner, id);
            u32 err = wait_access(h);
            if (err) {
                *error = err;
                return WaitFailed;
            }
            SyncObject *o = list[i] = h->sync;
            ready = h->cursor              ? h->cursor->completed
                    : h->completion        ? h->completion->done
                    : o->kind == OpenMutex ? (!o->holder || o->holder == holder)
                                           : o->signaled;
        }
        for (unsigned j = 0; j < i; j++)
            if (id == set->handles[j] || (set->all && list[i] && list[j] == list[i])) {
                *error = 87;
                return WaitFailed;
            }
        if (ready && selected == WaitLimit)
            selected = i;
        if (!ready)
            all_ready = 0;
    }
    // A pending APC can interrupt a valid alertable wait even when an
    // object is ready. Handle errors precede delivery. Do not acquire a
    // mutex or consume an event/semaphore on this path.
    if (interrupted & InterruptSet)
        return WaitIoCompletion;
    if (interrupted & ValidateSet)
        return WaitTimedOut; // the caller is still waiting for a queue condition
    if (selected == WaitLimit || (set->all && !all_ready))
        return WaitTimedOut;
    unsigned abandoned = 0;
    for (unsigned i = 0; i < set->n; i++) {
        if (!set->all && i != selected)
            continue;
        SyncObject *o = list[i];
        if (!o)
            continue;
        if (o->kind == OpenMutex) {
            abandoned |= o->abandoned;
            o->abandoned = 0;
            o->holder = holder;
            o->depth++;
        } else if (!o->manual)
            o->signaled--;
    }
    return (abandoned ? 128 : 0) + (set->all ? 0 : selected);
}
static u32 try_set(unsigned owner, unsigned thread, u32 *error) {
    const WaitSet *set = &wait_sets[owner][thread];
    if (set->n && set->released)
        return set->released - 1;
    return evaluate_set(owner, thread, error, 0);
}
// Release only waiters already registered at this instant. Complete
// wait-all atomically (including mutexes and semaphore decrements) and
// keep the result on the wait, never on the reset event. This also covers
// waits in threads whose process is busy running a different thread.
static void pulse_event(SyncObject *event) {
    event->signaled = 1;
    if (event->waiting)
        queue_wait_packets(event);
    if (event->signaled && event->watches)
        signal_pool_watches(event);
    for (unsigned owner = 0; owner < Clients && event->signaled; owner++) {
        for (unsigned slot = 0; slot < ThreadLimit && event->signaled; slot++) {
            WaitSet *set = &wait_sets[owner][slot];
            if (!set->n || set->released)
                continue;
            for (unsigned i = 0; i < set->n; i++) {
                const Handle *h = lookup(owner, set->handles[i]);
                if (!h || h->sync != event)
                    continue;
                u32 error = 0;
                u32 status = evaluate_set(owner, slot, &error, 0);
                if (status != WaitTimedOut && status != WaitFailed)
                    set->released = 1 + status;
                break;
            }
        }
    }
    event->signaled = 0;
}
// Validate the wait handle before publishing a signal. Never use try_set
// as a validation probe, since it consumes available synchronization state.
static u32 signal_before_wait(unsigned owner, unsigned slot, u64 signal, u32 target) {
    Handle *from = lookup(owner, signal);
    if (!from || !from->sync)
        return 6;
    if (target - ThreadToken >= ThreadLimit) {
        u32 err = wait_access(lookup(owner, target));
        if (err)
            return err;
    }
    unsigned kind = from->sync->kind;
    Message change = {.op = kind == OpenSemaphore ? PostSemaphore
                            : kind == OpenMutex   ? UnlockMutex
                                                  : Signal,
                      .a = 1,
                      .c = slot};
    sync_change(owner, from, &change);
    return change.error;
}
static void sync_control(unsigned owner, Message *m) {
    unsigned slot = m->a;
    unsigned bytes = m->n;
    u64 signal = m->value;
    m->n = 0;
    m->value = WaitFailed;
    if (slot >= ThreadLimit) {
        m->error = 87;
        return;
    }
    if (m->op == RetireThread) {
        retire_thread(owner, slot);
        m->value = 0;
        return;
    }
    if (m->op == CancelObjectWait) {
        // The worker can only cancel its own registrations. There are
        // no host thread handles or process IDs in this message.
        WaitSet *set = &wait_sets[owner][slot];
        if (bytes || m->b || m->c || signal || !set->n) {
            m->error = 87;
            return;
        }
        // A pulse that already released the thread precedes cancellation.
        m->b = set->released;
        set->n = 0;
        m->value = 0;
        return;
    }
    if (!bytes || bytes % 4 || bytes > WaitLimit * 4 || m->b > 1 ||
        ((m->c & ~(RetainSet | InterruptSet)) && (m->op != BeginWait || m->c != ValidateSet))) {
        m->error = 87;
        return;
    }
    if (m->op == SignalWait) {
        if (bytes != 4 || m->b) {
            m->error = 87;
            return;
        }
        u32 status = signal_before_wait(owner, slot, signal, decode(m->data, 4));
        if (status) {
            m->error = status;
            return;
        }
    }
    WaitSet *set = &wait_sets[owner][slot];
    set->released = 0;
    set->n = bytes / 4;
    set->all = !!m->b;
    for (unsigned i = 0; i < set->n; i++)
        set->handles[i] = decode(m->data + 4 * i, 4);
    m->value = evaluate_set(owner, slot, &m->error, m->c & (InterruptSet | ValidateSet));
    if (m->value != WaitTimedOut || !(m->c & RetainSet))
        set->n = 0;
}
