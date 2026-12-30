// A queue belongs to one local interpreter thread. A guest address is
// never a Linux function pointer. Do not publish callback targets, stack
// contents or arguments to the broker or another guest process.
enum { ApcLimit = 64, ApcDepth = 8 };
typedef struct {
    u64 target, parameter, second, third;
} UserApc;
typedef struct {
    UserApc pending[ApcLimit];
    u8 timer[ApcLimit]; // one-based slot for a cancellable timer APC
    unsigned head, count, deliver, depth, reserved;
} ApcQueue;
static ApcQueue apcs[ThreadLimit];
static void resume_wait(GuestThread *thread, u32 status);
static u32 timer_waiting;
static void collect_timer_apcs(void);
static unsigned sc_waiting;
static void sc_collect_local(void);
static int has_apc(int alertable) {
    if (alertable && timer_waiting)
        collect_timer_apcs();
    if (alertable && sc_waiting)
        sc_collect_local();
    return alertable && apcs[running].count;
}
static u32 alert_apc(void) {
    if (in_callback)
        fail("APC during loader notification", pc);
    apcs[running].deliver = 1;
    return WaitIoCompletion;
}
// The interpreter cannot switch guest threads during a disk RPC. Reserve
// queue capacity before changing file contents, then append without yielding.
static int apc_full(const ApcQueue *q) {
    if (timer_waiting && q->count + q->reserved >= ApcLimit)
        collect_timer_apcs(); // A peer may have retired a reservation.
    return q->count + q->reserved >= ApcLimit;
}
static int apc_space(const ApcQueue *q, u64 target) {
    if (apc_full(q))
        return error(8);
    if (!target || (arm && (target & 3)))
        return error(87);
    return 1;
}
static void append_apc(ApcQueue *q, UserApc item) {
    unsigned tail = (q->head + q->count) % ApcLimit;
    q->pending[tail] = item;
    q->timer[tail] = 0;
    q->count++;
}
static void interrupt_message(unsigned slot, u32 status) {
    GuestThread *t = &threads[slot];
    if (t->waiting_on & MsgObjects) {
        Message m = {.op = CancelObjectWait, .a = slot};
        if (rpc(&m))
            fail("message wait cancellation", slot);
        if (m.b)
            status = m.b - 1;
    }
    resume_wait(t, status);
    yield_thread = 1;
}
static void wake_apc(unsigned slot) {
    GuestThread *t = &threads[slot];
    ApcQueue *q = &apcs[slot];
    if (t->state == Blocked && t->alertable) {
        if (message_wait_id(t->waiting_on)) {
            // Let the gate unwind before dispatching the completion.
            interrupt_message(slot, WaitIoCompletion);
            return;
        }
        if (t->waiting_on == PORT_WAIT_BASE + slot) {
            // Let the retried gate deliver the failure and dispatch the APC.
            Message m = {.op = InterruptPort, .a = slot};
            if (!rpc(&m))
                fail("APC port interruption", slot);
            resume_wait(t, 0);
            yield_thread = 1;
            return;
        }
        if (t->waiting_on) {
            if (t->waiting_on != WAIT_SET_BASE + slot)
                fail("unexpected alertable wait", t->waiting_on);
            Message m = {.op = CancelObjectWait, .a = slot};
            if (rpc(&m))
                fail("APC wait cancellation", slot);
            if (m.b) {
                // The object won first. Keep the APC for an alertable wait.
                resume_wait(t, m.b - 1);
                yield_thread = 1;
                return;
            }
        }
        resume_wait(t, WaitIoCompletion);
        q->deliver = 1;
        yield_thread = 1;
    }
}
#include "scwatchapi.h"
#include "timerapc.h"
static u64 queue_apc(u64 target, u64 handle, u64 cookie) {
    GuestThread *t = handle == ~1ul ? &threads[running] : thread_object(handle);
    if (!t)
        return error(6);
    if (!thread_permits(handle, ThreadWriteContext))
        return error(5);
    if (t->state == Terminated)
        return error(31);
    unsigned slot = t - threads;
    ApcQueue *q = &apcs[slot];
    if (!apc_space(q, target))
        return 0;
    append_apc(q, (UserApc){.target = target, .parameter = cookie});
    wake_apc(slot);
    return 1;
}
