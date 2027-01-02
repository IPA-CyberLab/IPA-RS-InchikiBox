#include "nterrors.h"
static unsigned worker_threads = ThreadLimit;
static u64 thread_limit(const char *limit) {
    error(8);
    if (action_caller && !action_thread_limit)
        action_thread_limit = limit;
    if (attach_issue.active && attach_issue.current)
        attach_issue.limit = limit;
    return 0;
}
static u64 prepare_guest_thread(const u64 *a) {
    if (thread_count >= worker_threads)
        return thread_limit("thread-slots");
    StackRegion stack_plan;
    if (!plan_stack(a[1], (u32)a[4], &stack_plan))
        return thread_limit((a[4] & StackReserveFlag) && a[1] > StackReserveLimit
                                ? "stack-reserve"
                                : a[1] > StackPoolLimit && !(a[4] & StackReserveFlag)
                                      ? "stack-commit"
                                      : "stack-pool");
    if (!job_worker(process_slot()) && !driver_worker) {
        Message publish = {.op = PublishThread, .a = thread_count};
        if (!rpc(&publish))
            return 0;
    }
    unsigned index = thread_count++;
    thread_memory |= 1u << index;
    GuestThread *t = &threads[index];
    assign_stack(index, stack_plan);
    t->state = ((u32)a[4] & 4) ? Suspended : Runnable;
    t->suspensions = (t->state == Suspended);
    t->open = 1;
    t->start = a[2];
    t->parameter = a[3];
    identity(index);
    mark_thread_time(index, 0);
    if (a[5])
        save(a[5], 4, thread_id(index));
    if (t->state == Runnable)
        yield_thread = 1;
    return ThreadHandle + 4 * index;
}
static u64 create_thread(const u64 *a) {
    if ((u32)a[4] & ~(4u | StackReserveFlag))
        return error(50);
    u32 inherit;
    if (!default_security(a[0], &inherit))
        return 0;
    if (inherit)
        return error(50);
    if (thread_count >= worker_threads)
        return thread_limit("thread-slots");
    if (arm && a[2] % 4)
        return error(87);
    access_at(a[2], arm ? 4 : 1, X);
    if (a[5])
        access_at(a[5], 4, W);
    return prepare_guest_thread(a);
}
static u64 block_deadline(u64 event, unsigned join, u64 end, int native) {
    if (in_callback)
        fail("blocking TLS callback", running);
    GuestThread *t = &threads[running];
    t->state = Blocked;
    t->native_wait = native;
    t->waiting_on = event;
    t->join = join;
    t->until = end;
    yield_thread = 1;
    // Replaced in the saved context before this thread executes again.
    return 0;
}
static u64 block_until(u64 event, unsigned join, u32 milliseconds) {
    u64 end = ~0ul;
    if (milliseconds != 0xffffffffu) {
        Message now = {.op = Timestamp};
        end = rpc(&now) + milliseconds * 1000000ul;
    }
    return block_deadline(event, join, end, 0);
}
static u64 try_wait_timed(u32 count, int many, u64 handles, int all, int flags, u64 signal, u32 ms,
                          u64 *deadline) {
    if (!count || count > WaitLimit) {
        last_error = 87;
        return WaitFailed;
    }
    if (many)
        access_at(handles, count * 8, R);
    Message m = {.op = signal ? SignalWait : BeginWait,
                 .value = signal,
                 .n = count * 4,
                 .a = running,
                 .b = all,
                 .c = flags,
                 .wait_ms = ms};
    for (unsigned i = 0; i < count; i++) {
        u64 h = many ? load(handles + 8 * i, 8) : handles;
        GuestThread *thread = h == ~1ul ? threads + running : thread_object(h);
        if (thread) {
            if (!thread_permits(h, CanWait))
                return error(5), WaitFailed;
            h = ThreadToken + (thread - threads);
        } else if (!object_number(h) && !net_number(h)) {
            last_error = 6;
            return WaitFailed;
        }
        encode(m.data + 4 * i, 4, h);
    }
    u64 result = rpc(&m);
    if (deadline && result == WaitTimedOut)
        *deadline = ms == 0xffffffffu ? ~0ul : ((u64)m.c << 32) | m.b;
    return result;
}
static u64 try_wait(u32 count, int many, u64 handles, int all, int flags, u64 signal) {
    // Native and message waits already have an absolute deadline.
    return try_wait_timed(count, many, handles, all, flags, signal, 0, 0);
}
static u64 wait_objects(unsigned id, const u64 *a) {
    int many = id == ApiWaitForMultipleObjects || id == ApiWaitForMultipleObjectsEx;
    int signal = id == ApiSignalObjectAndWait;
    u32 count = many ? (u32)a[0] : 1, ms = many ? (u32)a[3] : signal ? (u32)a[2] : (u32)a[1];
    if (signal && !a[0]) {
        last_error = 6;
        return WaitFailed;
    }
    int alertable = (id == ApiWaitForSingleObjectEx && (u32)a[2]) ||
                    (id == ApiWaitForMultipleObjectsEx && (u32)a[4]) || (signal && (u32)a[3]);
    if (nesting && !in_action_body() && (!in_window_body() || alertable) && ms &&
        !has_apc(alertable))
        fail("blocking wait inside guest callback", id);
    int flags = has_apc(alertable) ? InterruptSet : ms ? RetainSet : 0;
    u64 end;
    u64 result = try_wait_timed(count, many, a[many || signal], many && (u32)a[2], flags,
                                signal ? a[0] : 0, ms, &end);
    if (result == WaitIoCompletion)
        return alert_apc();
    if (signal && result != WaitFailed && thread_count > 1)
        yield_thread = 1;
    if (result != WaitTimedOut || !ms)
        return result;
    threads[running].alertable = alertable;
    return block_deadline(WAIT_SET_BASE + running, 0, end, 0);
}
enum { ReportSwitch = 1, ReportNtYield = 2, ReportSleep = 3 };
// WaitBatch can wake another thread. Only the final scheduler choice
// determines the result, after the calling convention has unwound.
static u32 request_yield(unsigned report) {
    if ((!nesting || in_action_body()) && !in_callback) {
        threads[running].report_yield = report;
        yield_thread = 1;
    }
    return report == ReportNtYield ? NtNoYield : 0;
}
#include "threadcontext.h"
static u64 thread_priority(unsigned id, u64 handle, u32 value) {
    GuestThread *t = handle == ~1ul ? threads + running : thread_object(handle);
    u32 mask = id == ApiGetThreadPriority ? ThreadQueryLimited : ThreadSetLimited;
    if (!t || !thread_permits(handle, mask)) {
        error(t ? 5 : 6);
        return id == ApiGetThreadPriority ? 0x7fffffffu : 0;
    }
    if (id == ApiGetThreadPriority)
        return (u32)t->priority;
    if (t->state == Terminated)
        return error(5);
    // The two background modes also change I/O and memory scheduling.
    // Never report that those policies have been applied.
    if (value == 0x10000 || value == 0x20000)
        return error(50);
    int next = (int)value;
    if (next != -15 && next != 15 && (next < -2 || next > 2))
        return error(87);
    if (t->priority != next) {
        t->priority = next;
        if (t->state == Runnable && !t->suspensions && !in_callback && !nesting)
            yield_thread = 1;
    }
    return 1;
}
static u64 schedule_api(unsigned id, const u64 *a) {
    if (id == ApiGetThreadDescription || id == ApiSetThreadDescription)
        return thread_description(id, a[0], a[1]);
    if (id == ApiGetThreadPriority || id == ApiSetThreadPriority)
        return thread_priority(id, a[0], id == ApiSetThreadPriority ? a[1] : 0);
    if (id == ApiSuspendThread || id == ApiResumeThread)
        return suspension_change(id, a[0]);
    if (id == ApiGetThreadContext || id == ApiSetThreadContext)
        return guest_thread_context(id, a);
    if (id == ApiSwitchToThread)
        return request_yield(ReportSwitch);
    if (id == ApiQueueUserAPC)
        return queue_apc(a[0], a[1], a[2]);
    if (id == ApiOpenThread)
        return open_thread(a[0], a[1], a[2]);
    if (id == ApiCreateThread)
        return create_thread(a);
    if (id == ApiSleep || id == ApiSleepEx) {
        int alertable = id == ApiSleepEx && (u32)a[1];
        if (has_apc(alertable))
            return alert_apc();
        if (!(u32)a[0])
            return request_yield(ReportSleep);
        threads[running].alertable = alertable;
        return block_until(0, 0, a[0]);
    }
    if (id == ApiSetThreadPriorityBoost || id == ApiGetThreadPriorityBoost) {
        GuestThread *target = a[0] == ~1ul ? threads + running : thread_object(a[0]);
        if (!target)
            return error(6);
        u32 mask = id == ApiGetThreadPriorityBoost ? ThreadQueryLimited : ThreadSetLimited;
        if (!thread_permits(a[0], mask) || target->state == Terminated)
            return error(5);
        if (id == ApiGetThreadPriorityBoost) {
            if (!a[1])
                return error(87);
            save(a[1], 4, target->disable_boost);
        } else {
            target->disable_boost = !!(u32)a[1];
            if (target->disable_boost)
                target->io_ready = 0;
        }
        return 1;
    }
    GuestThread *t = (a[0] == ~1ul && (id == ApiGetThreadId || id == ApiGetExitCodeThread ||
                                       id == ApiGetThreadTimes))
                         ? threads + running
                         : thread_object(a[0]);
    if (!t) {
        last_error = 6;
        return 0;
    }
    if (!thread_permits(a[0], ThreadQueryLimited))
        return error(5);
    if (id == ApiGetThreadTimes)
        return get_thread_times(t - threads, a);
    if (id == ApiGetExitCodeThread) {
        if (!a[1])
            return error(87);
        save(a[1], 4, t->state == Terminated ? t->status : 259);
        return 1;
    }
    if (id == ApiGetThreadId)
        return thread_id(t - threads);
    fail("unsupported thread operation", id);
}
static void switch_out(GuestThread *t) {
    memcpy(t->regs, reg, sizeof reg);
    memcpy(t->simd, vectors, sizeof vectors);
    t->floating = fpu;
    t->ip = pc;
    t->z = zero;
    t->c = carry;
    t->n = negative;
    t->v = overflow;
    t->p = parity;
    t->af = auxiliary;
    t->df = direction_flag;
}
static void switch_in(GuestThread *t) {
    memcpy(reg, t->regs, sizeof reg);
    memcpy(vectors, t->simd, sizeof vectors);
    fpu = t->started ? t->floating : (FloatState)INITIAL_FLOAT_STATE;
    pc = t->ip;
    zero = t->z;
    carry = t->c;
    negative = t->n;
    overflow = t->v;
    parity = t->p;
    auxiliary = t->af;
    direction_flag = t->df;
    last_error = load(TEB + 0x68, 4);
    if (!t->started) {
        t->started = 1;
        notify_threads(2);
    } else if (t->next_job) {
        // Keep the worker's TEB and thread-local state. A new callback
        // is not a new thread attach.
        begin_thread_entry(t);
    }
}
// Keep the thread asleep in WaitBatch. Directory and file lock
// completions can wake the last blocked thread from collect_pending.
#define WATCH_WAIT 0xfffffffffffff005ul
enum { OverlapPending = 259 };
typedef struct {
    u64 ov, bytes;
    int extended;
    u64 flags;
} ResultWait;
static ResultWait result_waits[ThreadLimit];
static u32 net_result_error(u32 status) {
    if (status == 0x80000005u)
        return NetTooBig;
    if (status == 0xc000020du)
        return NetReset;
    if (status == 0xc000013bu)
        return NetShutdownError;
    return dos_status(status);
}
static u32 result_status(u64 ov, u64 bytes, u64 flags) {
    u32 status = load(ov, 4);
    if (status == OverlapPending)
        return 996;
    save(bytes, 4, load(ov + 8, 4));
    if (flags) {
        if (status >> 31)
            return net_result_error(status);
        save(flags, 4, 0);
    }
    return status >> 31 ? dos_status(status) : 0;
}
#include "boost.h"
static void resume_wait(GuestThread *t, u32 result) {
    if (result != WaitTimedOut && result != WaitFailed &&
        (t->waiting_on == WATCH_WAIT || t->waiting_on - PIPE_WAIT_BASE < ThreadLimit ||
         t->waiting_on - PORT_WAIT_BASE < ThreadLimit ||
         t->waiting_on - NET_WAIT_BASE < ThreadLimit))
        completed_io(t);
    t->state = Runnable;
    if (!t->waiting_on && !t->join && result == WaitTimedOut)
        result = 0; // SleepEx or NtDelayExecution
    unsigned slot = t - threads;
    ResultWait *w = &result_waits[slot];
    if (w->ov) {
        u32 err = result ? result : result_status(w->ov, w->bytes, w->flags);
        if (result != WaitFailed && (err || w->extended))
            save(TEB_AT(slot) + 0x68, 4, err);
        result = !err;
        *w = (ResultWait){0};
    }
    // A message wait retries the API gate with its original arguments.
    if (message_wait_id(t->waiting_on)) {
        message_waits[slot].retry = 1;
        message_waits[slot].result = result;
    } else if (t->waiting_on != QUEUE_WAIT && t->waiting_on != WINDOW_WAIT &&
               t->waiting_on - NET_WAIT_BASE >= ThreadLimit &&
               t->waiting_on - SERVICE_PORT_WAIT >= SystemPorts &&
               t->waiting_on - PIPE_WAIT_BASE >= ThreadLimit &&
               t->waiting_on - PORT_WAIT_BASE >= ThreadLimit)
        t->regs[0] = result;
    t->join = t->waiting_on = t->until = t->native_wait = t->alertable = 0;
}
#include "apcframe.h"
#include "localsync.h"
#include "address.h"
#include "once.h"
// One process-wide deadline, independent of guest handles or threads.
// The pool implementation supplies the dispatch function on first use.
static struct {
    u64 due;
    void (*expire)(void);
    u32 waits;
    void (*collect)(void);
} pool_clock;
static int pool_pending(void) {
    return pool_clock.due || pool_clock.waits;
}
static int pool_wakeup(unsigned code) {
    if (code == PoolTimerReady && pool_clock.due) {
        pool_clock.expire();
        return 1;
    }
    if (code == PoolWaitReady && pool_clock.waits) {
        pool_clock.collect();
        return 1;
    }
    return 0;
}
static void schedule(void) {
    unsigned next;
    switch_out(&threads[running]);
    yield_thread = 0;
    quantum = scheduling_quantum;
recheck:
    if (io_notices && collect_notices)
        collect_notices(0);
    Message batch = {.op = WaitBatch};
    unsigned slot[ThreadLimit];
    unsigned count = 0;
    for (unsigned i = 0; i < thread_count; i++) {
        GuestThread *t = &threads[i];
        if (t->state == Blocked && t->join && threads[t->join].state == Terminated)
            resume_wait(t, 0);
        // A process-local waiter needs the broker only for its deadline.
        int local = t->waiting_on == LOCAL_WAIT;
        if (t->state == Blocked && ((!t->join && !local) || t->until != ~0ul)) {
            if (t->waiting_on - PORT_WAIT_BASE < ThreadLimit)
                batch.c = 1;
            slot[count++] = i;
            encode(batch.data + batch.n, 8,
                   local || t->waiting_on == WATCH_WAIT ? 0 : t->waiting_on);
            encode(batch.data + batch.n + 8, 8, t->until);
            batch.n += 16;
        }
        if (t->state == Runnable && !t->suspensions) {
            batch.a = 1; // nonblocking poll when another thread can run
            batch.b |= 1u << i;
        }
    }
    // A deadline or handle registration belongs to the channel. Only
    // synthesize an empty infinite wait when no guest thread is waiting.
    // This also permits delivery with all eight wait records in use.
    int fired = 0;
    if (pool_pending() && !count) {
        slot[count++] = ThreadLimit;
        encode(batch.data, 8, 0);
        encode(batch.data + 8, 8, ~0ul);
        batch.n = 16;
    }
    int cacheable =
        count && !pool_pending() && !pending_io && !io_notices && !sc_waiting && !timer_waiting;
    u64 key = cacheable ? idle_poll_key(&batch) : 0;
    int skip = cacheable && batch.b == idle_runnable &&
               ((key && idle_waits == key) ||
                (idle_waits == TIMED_POLL_KEY && reuse_timed_probe(&batch)));
    if (count && !skip) {
        unsigned runnable = batch.b;
        int remember = cacheable && !key && poll_permission && batch.a && runnable;
        if (remember)
            remember_timed_probe(&batch);
        unsigned short_waits = pack_system_waits(&batch);
        u64 result = rpc(&batch);
        if (pool_wakeup(batch.c)) {
            fired = 1;
            goto choose;
        }
        if (batch.c == TimerWaitReady && timer_waiting) {
            collect_timer_apcs();
            goto recheck;
        }
        if (batch.c == ScWaitReady && sc_waiting) {
            sc_collect_local();
            goto recheck;
        }
        if (batch.c == PipeDeferred && batch.notices && collect_notices) {
            collect_notices(0);
            goto recheck;
        }
        if (batch.a)
            service_command = batch.a;
        if (result >> count || !expand_wait_results(&batch, short_waits, count))
            fail("invalid wait response", result);
        if (batch.b == TimedPollHint && remember)
            key = TIMED_POLL_KEY;
        if (batch.b && key && !result && !batch.a && !batch.c && !io_notices) {
            idle_waits = key;
            idle_runnable = runnable;
        }
        for (unsigned j = 0; j < count; j++) {
            if (result & (1u << j)) {
                if (slot[j] == ThreadLimit)
                    fail("unexpected infinite pool wait result", j);
                if (threads[slot[j]].waiting_on == LOCAL_WAIT) {
                    if (address_waits[slot[j]].address)
                        finish_address_wait(slot[j], 1);
                    else
                        reacquire_guard(slot[j], 1);
                    continue;
                }
                u32 status = decode(batch.data + 8 * j, 4);
                if (threads[slot[j]].native_wait) {
                    if (status == WaitFailed) {
                        status = native_error(decode(batch.data + 8 * j + 4, 4));
                    } else if (!threads[slot[j]].waiting_on && status == WaitTimedOut)
                        status = 0; // completion of NtDelayExecution
                } else if (status == WaitFailed)
                    save(TEB_AT(slot[j]) + 0x68, 4, decode(batch.data + 8 * j + 4, 4));
                resume_wait(&threads[slot[j]], status);
            }
        }
    }
choose:
    next = next_runnable();
    if (next != ThreadLimit) {
        GuestThread *previous = &threads[running];
        if (previous->report_yield) {
            if (next != running)
                previous->regs[0] = previous->report_yield == ReportSwitch;
            previous->report_yield = 0;
        }
        if (next != running) {
            charge_thread_time();
            exclusive_bytes = 0;
        }
        running = next;
        switch_in(&threads[next]);
        if (apcs[next].deliver)
            start_apc();
        return;
    }
    if (fired)
        goto recheck; // A timer queued work behind two busy callbacks.
    fail("no runnable thread or pending wakeup", thread_count);
}
