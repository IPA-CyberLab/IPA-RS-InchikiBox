// The process default pool shares the interpreter's thread and stack
// limits. No host callback, native guest code or Linux worker is created.
enum { PoolWorkers = 2, PoolObjects = PoolWaitSlots, PoolQueue = 64 };
typedef struct {
    u64 handle, completion;
    unsigned members, closing, waiter;
} TimerQueue;
typedef struct {
    TimerQueue *queue;
    u64 handle, routine, context, due, period;
    unsigned timer, timer_set, watch;
    u64 source, completion;
    u32 registered, repeat, interval;
    unsigned outstanding, associated, waiters, closing;
    u32 mib_token, mib_kind, mib_family;
} PoolWork;
typedef struct {
    PoolWork *work;
    u64 routine, context;
    unsigned legacy, wait_result;
} PoolItem;
typedef struct {
    PoolItem item;
    u64 event, semaphore, mutex, critical;
    u32 count, disassociated;
} PoolRun;
static PoolWork pool_objects[PoolObjects];
static PoolItem pool_queue[PoolQueue];
static PoolRun pool_runs[ThreadLimit];
static u64 pool_instances[ThreadLimit];
static unsigned pool_size, pool_queued;

static void timer_queue_drop(TimerQueue *queue);
static void pool_release(PoolWork *work) {
    // Disassociate releases waiters early, but not the object itself.
    if (!work->associated) {
        for (unsigned bits = work->waiters; bits; bits &= bits - 1)
            resume_wait(&threads[__builtin_ctz(bits)], work->registered || work->queue);
        work->waiters = 0;
    }
    if (work->closing && !work->outstanding) {
        if (work->completion && !sync_api(ApiSetEvent, (u64[]){work->completion, 0, 0, 0}))
            fail("pool completion event", last_error);
        Block *storage = by_handle(work->handle);
        if (!storage || storage->kind != WorkAllocation)
            fail("lost thread pool work object", work->handle);
        discard(storage);
        if (work->queue)
            timer_queue_drop(work->queue);
        *work = (PoolWork){0};
    }
}
static PoolWork *pool_object(u64 handle) {
    for (unsigned i = 0; i < PoolObjects; i++)
        if (handle && pool_objects[i].handle == handle && !pool_objects[i].closing &&
            !pool_objects[i].registered && !pool_objects[i].queue && !pool_objects[i].mib_token)
            return pool_objects + i;
    fail("invalid or closed thread pool work", handle);
}
static PoolWork *new_pool_object(u64 routine, u64 context) {
    for (unsigned i = 0; i < PoolObjects; i++) {
        PoolWork *work = pool_objects + i;
        if (work->handle)
            continue;
        Block *storage = allocate(32, WorkAllocation);
        if (!storage)
            break;
        *work = (PoolWork){.handle = storage->handle, .routine = routine, .context = context};
        return work;
    }
    return 0;
}
static void pool_assign(unsigned slot, PoolItem item) {
    GuestThread *t = threads + slot;
    pool_runs[slot] = (PoolRun){.item = item};
    t->start = item.routine;
    t->parameter = item.legacy ? item.context : pool_instances[slot];
    t->second = item.legacy ? item.wait_result == WaitTimedOut : item.context;
    t->third = item.work ? item.work->handle : 0;
    t->fourth = item.wait_result;
    if (item.work && item.work->mib_token) {
        // IP Helper callback ABI: CallerContext, optional Row, type.
        t->parameter = item.context;
        t->second = 0;
        t->third = item.wait_result;
        t->fourth = 0;
    }
    t->next_job = t->started;
    t->state = Runnable;
    yield_thread = 1;
}
static int pool_post(PoolItem item) {
    unsigned slot = 0;
    for (unsigned i = 1; i < thread_count; i++)
        if (threads[i].state == PoolIdle) {
            slot = i;
            break;
        }
    if (!slot && pool_size < PoolWorkers && thread_count < worker_threads) {
        Block *instance = allocate(32, WorkAllocation);
        if (!instance)
            return error(8);
        u64 storage = instance->handle;
        const u64 args[6] = {0, 0, item.routine, 0, 0, 0};
        u64 handle = create_thread(args);
        if (!handle) {
            discard(by_handle(storage));
            return 0;
        }
        slot = (handle - ThreadHandle) / 4;
        // The pool owns this thread. There is no public CreateThread
        // handle. The worker can still use its own pseudo-handle.
        threads[slot].open = 0;
        threads[slot].pool_thread = 1;
        pool_instances[slot] = storage;
        pool_size++;
    }
    if (!slot && (!pool_size || pool_queued == PoolQueue))
        return error(8);
    if (item.work) {
        item.work->outstanding++;
        item.work->associated++;
    }
    if (slot)
        pool_assign(slot, item);
    else
        pool_queue[pool_queued++] = item;
    return 1;
}
static void cancel_pool_work(PoolWork *work) {
    unsigned keep = 0;
    for (unsigned i = 0; i < pool_queued; i++) {
        if (pool_queue[i].work == work) {
            work->outstanding--;
            work->associated--;
        } else
            pool_queue[keep++] = pool_queue[i];
    }
    pool_queued = keep;
    pool_release(work);
}
static void finish_pool_work(void) {
    PoolRun *run = pool_runs + running;
    if (!run->item.routine || apcs[running].depth)
        fail("invalid thread pool callback return", running);
    if (run->critical)
        local_sync_api(ApiLeaveCriticalSection, (u64[]){run->critical, 0, 0, 0});
    if (run->mutex && !sync_api(ApiReleaseMutex, (u64[]){run->mutex, 0, 0, 0}))
        fail("thread pool mutex release", last_error);
    if (run->semaphore && !sync_api(ApiReleaseSemaphore, (u64[]){run->semaphore, run->count, 0, 0}))
        fail("thread pool semaphore release", last_error);
    if (run->event && !sync_api(ApiSetEvent, (u64[]){run->event, 0, 0, 0}))
        fail("thread pool event release", last_error);
    PoolWork *work = run->item.work;
    if (work) {
        if (!run->disassociated)
            work->associated--;
        work->outstanding--;
        pool_release(work);
    }
    *run = (PoolRun){0};
    if (pool_queued) {
        PoolItem next = pool_queue[0];
        pool_queued--;
        memmove(pool_queue, pool_queue + 1, pool_queued * sizeof(PoolItem));
        pool_assign(running, next);
        return;
    }
    threads[running].state = PoolIdle;
    yield_thread = 1;
    for (unsigned i = 0; i < thread_count; i++)
        if (threads[i].state != PoolIdle && threads[i].state != Terminated)
            return;
    threads[running].state = Runnable;
    yield_thread = 0;
    exit_process(0);
}
static u64 pool_on_return(unsigned id, const u64 *a) {
    PoolRun *run = pool_runs + running;
    if (!a[0] || a[0] != pool_instances[running] || !run->item.routine || run->item.legacy)
        fail("invalid thread pool callback instance", a[0]);
    if (id == ApiDisassociateCurrentThreadFromCallback) {
        if (run->disassociated)
            fail("thread pool callback already disassociated", running);
        run->disassociated = 1;
        PoolWork *work = run->item.work;
        if (work) {
            work->associated--;
            pool_release(work);
        }
        return 0;
    }
    u64 *destination;
    switch (id) {
    case ApiSetEventWhenCallbackReturns:
        destination = &run->event;
        break;
    case ApiReleaseMutexWhenCallbackReturns:
        destination = &run->mutex;
        break;
    case ApiReleaseSemaphoreWhenCallbackReturns:
        destination = &run->semaphore;
        if (!(u32)a[2] || (u32)a[2] > 0x7fffffffu)
            fail("invalid thread pool semaphore count", a[2]);
        run->count = a[2];
        break;
    case ApiLeaveCriticalSectionWhenCallbackReturns:
        destination = &run->critical;
        break;
    default:
        fail("thread pool callback operation", id);
    }
    if (!a[1] || *destination)
        fail("empty or repeated thread pool return action", id);
    *destination = a[1];
    return 0;
}
#include "pooltimer.h"
#include "poolwaitapi.h"
#include "regwait.h"
#include "timerqueue.h"
static u64 pool_api(unsigned id, const u64 *a) {
    if (id >= ApiCreateTimerQueue && id <= ApiDeleteTimerQueueEx)
        return timer_queue_api(id, a);
    if (id == ApiRegisterWaitForSingleObject || id == ApiRegisterWaitForSingleObjectEx)
        return register_pool_wait(id, a);
    if (id == ApiUnregisterWait || id == ApiUnregisterWaitEx)
        return unregister_pool_wait(a[0], id == ApiUnregisterWaitEx ? a[1] : 0);
    if (id == ApiQueueUserWorkItem || id == ApiTrySubmitThreadpoolCallback ||
        id == ApiCreateThreadpoolWork || id == ApiCreateThreadpoolTimer ||
        id == ApiCreateThreadpoolWait) {
        int legacy = id == ApiQueueUserWorkItem;
        if (!a[0] || (arm && (a[0] & 3)))
            return error(87);
        if (!image_fetch(a[0], arm ? 4 : 1))
            return error(50);
        // Default process environment only. Persistent and long-running
        // work use the same bounded reusable guest threads. Do not grant
        // impersonation or process-wide limit changes.
        if (legacy ? (u32)a[2] & ~(1u | 16u | 128u) : a[2] != 0)
            return error(50);
        if (id != ApiCreateThreadpoolWork && id != ApiCreateThreadpoolTimer &&
            id != ApiCreateThreadpoolWait)
            return pool_post((PoolItem){.routine = a[0], .context = a[1], .legacy = legacy});
        PoolWork *work = new_pool_object(a[0], a[1]);
        if (!work)
            return error(8);
        work->timer = id == ApiCreateThreadpoolTimer;
        work->watch = id == ApiCreateThreadpoolWait;
        return work->handle;
    }
    int timer = id == ApiSetThreadpoolTimer || id == ApiSetThreadpoolTimerEx ||
                id == ApiIsThreadpoolTimerSet || id == ApiWaitForThreadpoolTimerCallbacks ||
                id == ApiCloseThreadpoolTimer;
    int watch = id == ApiSetThreadpoolWait || id == ApiSetThreadpoolWaitEx ||
                id == ApiWaitForThreadpoolWaitCallbacks || id == ApiCloseThreadpoolWait;
    if (!timer && !watch && id != ApiSubmitThreadpoolWork &&
        id != ApiWaitForThreadpoolWorkCallbacks && id != ApiCloseThreadpoolWork)
        return pool_on_return(id, a);
    PoolWork *work = pool_object(a[0]);
    if (timer != (int)work->timer || watch != (int)work->watch)
        fail("thread pool object type", id);
    if (timer) {
        if (id == ApiIsThreadpoolTimerSet)
            return work->timer_set;
        if (pool_clock.due)
            expire_pool_timers();
        if (id == ApiSetThreadpoolTimer || id == ApiSetThreadpoolTimerEx)
            return set_pool_timer(work, a);
        // Joining without cancellation leaves a future timer armed.
        if (id == ApiCloseThreadpoolTimer || (u32)a[1]) {
            work->timer_set = 0;
            work->due = work->period = 0;
            refresh_pool_clock();
        }
    }
    if (watch) {
        if (id == ApiSetThreadpoolWait || id == ApiSetThreadpoolWaitEx) {
            if (id == ApiSetThreadpoolWaitEx && a[3])
                fail("reserved thread pool wait argument", id);
            return set_pool_wait(work, a[1], a[2]);
        }
        if (id == ApiCloseThreadpoolWait || (u32)a[1])
            set_pool_wait(work, 0, 0);
        else if (pool_clock.waits)
            take_pool_waits();
    }
    if (id == ApiSubmitThreadpoolWork) {
        if (!pool_post(
                (PoolItem){.work = work, .routine = work->routine, .context = work->context}))
            fail("thread pool work submission", last_error);
    } else if (id == ApiWaitForThreadpoolWorkCallbacks ||
               id == ApiWaitForThreadpoolTimerCallbacks ||
               id == ApiWaitForThreadpoolWaitCallbacks) {
        if ((u32)a[1])
            cancel_pool_work(work);
        if (work->associated) {
            PoolRun *run = pool_runs + running;
            if (run->item.work == work && !run->disassociated)
                fail("waiting for current thread pool callback", running);
            if (nesting)
                fail("thread pool wait inside guest callback", running);
            work->waiters |= 1u << running;
            return block_deadline(LOCAL_WAIT, 0, ~0ul, 0);
        }
    } else {
        work->closing = 1;
        pool_release(work);
    }
    return 0;
}
