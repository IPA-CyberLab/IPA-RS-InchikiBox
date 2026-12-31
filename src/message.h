// Per-thread message queues. No guest pointer to MSG is retained across a
// scheduling point. An awakened thread re-enters the import gate to dequeue.
// Private posted messages and broker input have independent lifetimes.
// Leave room for a full IME result plus queued lifecycle notifications.
enum { TimerMessage = 0x113, TimerLimit = 16, UiPostLimit = 128 };
typedef struct {
    u64 hwnd;
    u32 message, input;
    u64 wp, lp;
    u32 time, point, kind, trail;
} Posted;
typedef struct {
    Posted items[UiPostLimit];
    unsigned count, active;
    int quit_pending, quit_hint;
    u32 quit_code, wake;
    u32 last_time, last_point, changed, synthetic;
    u8 keys[256];
    // The queue remembers the last insertion point after DestroyCaret.
    int caret_x, caret_y;
} MessageQueue;
static MessageQueue queues[ThreadLimit];
#include "keyboard.h"
typedef struct {
    u64 hwnd, id, proc, interval, due;
    unsigned owner;
} GuiTimer;
static GuiTimer timers[TimerLimit];
static u64 timer_id = 0x5000;
static int enqueue_message(unsigned owner, u64 hwnd, u32 message, u64 wp, u64 lp, u32 time,
                           u32 kind) {
    MessageQueue *q = &queues[owner];
    if (q->count >= UiPostLimit)
        return error(1816);
    q->items[q->count++] = (Posted){hwnd, message, 0, wp, lp, time, q->last_point, kind, 0};
    q->changed |= kind;
    GuestThread *target = &threads[owner];
    if (target->state == Blocked && message_wait_id(target->waiting_on) &&
        (message_waits[owner].interest & kind))
        interrupt_message(owner, WaitTimedOut);
    if (target->state == Blocked &&
        (target->waiting_on == WINDOW_WAIT || target->waiting_on == QUEUE_WAIT)) {
        resume_wait(target, 0);
        yield_thread = 1;
    }
    return 1;
}
static int post_at(unsigned owner, u64 hwnd, u32 message, u64 wp, u64 lp, u32 time) {
    return enqueue_message(owner, hwnd, message, wp, lp, time, QsPosted);
}
static int post(u64 hwnd, u32 message, u64 wp, u64 lp) {
    return post_at(hwnd ? window.owner : running, hwnd, message, wp, lp, uptime_ns() / 1000000);
}
static int post_thread(u32 tid, u32 message, u64 wp, u64 lp) {
    for (unsigned i = 0; i < thread_count; i++)
        if (thread_id(i) == tid && (thread_memory & (1u << i)) && queues[i].active)
            return post_at(i, 0, message, wp, lp, uptime_ns() / 1000000);
    return error(1444);
}
static u64 change_timer(int cancel, const u64 *a) {
    if (a[0] && (!local_window(a[0]) || window.owner != running))
        return error(1400);
    GuiTimer *available = 0;
    for (unsigned i = 0; i < TimerLimit; i++) {
        GuiTimer *t = timers + i;
        if (!t->id) {
            available = t;
            continue;
        }
        if (t->owner == running && t->hwnd == a[0] && t->id == a[1]) {
            available = t;
            break;
        }
    }
    if (cancel) {
        if (!available || !available->id)
            return error(87);
        available->id = 0;
        return 1;
    }
    if (!available)
        return error(1816);
    if (a[3]) {
        if (arm && (a[3] & 3))
            return error(87);
        access_at(a[3], arm ? 4 : 1, X);
    }
    if (a[0] && !a[1])
        return error(87);
    unsigned ms = a[2];
    if (ms < 10)
        ms = 10;
    if (ms > 0x7fffffff)
        ms = 0x7fffffff;
    u64 id = a[0] || available->id ? a[1] : ++timer_id;
    u64 interval = ms * 1000000ul;
    *available = (GuiTimer){a[0], id, a[3], interval, uptime_ns() + interval, running};
    return id;
}
static int matches_message(u64 hwnd, u32 msg, const u64 *a) {
    if (held_message(hwnd))
        return 0;
    if (a[1] == ~0ul ? hwnd != 0 : a[1] && a[1] != hwnd && !child_of(a[1], hwnd))
        return 0;
    u32 min = a[2], max = a[3];
    return (!min && !max) || (msg >= min && msg <= max);
}
static u64 message_timer(const u64 *a) {
    GuiTimer *next = 0;
    for (unsigned i = 0; i < TimerLimit; i++) {
        GuiTimer *t = timers + i;
        if (t->id && t->owner == running && matches_message(t->hwnd, TimerMessage, a) &&
            (!next || t->due < next->due))
            next = t;
    }
    if (!next)
        return ~0ul;
    u64 now = uptime_ns();
    if (now < next->due)
        return session_start + next->due;
    // WM_TIMER is low priority. A slow reader never builds up a backlog.
    if (!enqueue_message(running, next->hwnd, TimerMessage, next->id, next->proc, now / 1000000,
                         QsTimer))
        fail("timer queue full", running);
    next->due = now + next->interval;
    return 0;
}
static void encode_message(Posted item, u64 destination) {
    u8 *out = access_at(destination, 48, W);
    memset(out, 0, 48);
    encode(out, 8, item.hwnd);
    encode(out + 8, 4, item.message);
    encode(out + 16, 8, item.wp);
    encode(out + 24, 8, item.lp);
    encode(out + 32, 4, item.time);
    encode(out + 36, 4, item.point & 0xffff);
    encode(out + 40, 4, item.point >> 16);
}
static void write_message(MessageQueue *q, Posted item, u64 destination) {
    encode_message(item, destination);
    q->last_time = item.time;
    q->last_point = item.point;
}
static void dequeue_item(MessageQueue *q, unsigned i) {
    Posted item = q->items[i];
    if (item.input)
        key_transition(q, item.input, item.message == WmKeyUp || item.message == WmSysKeyUp);
    q->count--;
    memmove(q->items + i, q->items + i + 1, (q->count - i) * sizeof(item));
}
static u64 remove_message(unsigned i, u64 destination, int peek, int remove, int ansi) {
    MessageQueue *q = &queues[running];
    Posted item = q->items[i];
    if (ansi && item.message == ImeCharacter && !packed_ime_character(&item.wp))
        return peek ? 0 : WaitFailed;
    if (character_message(item.message) && !inspect_character(ansi, &item.wp, &item.trail))
        return peek ? 0 : WaitFailed;
    write_message(q, item, destination);
    if (remove) {
        if (item.trail)
            q->items[i].trail = item.trail;
        else
            dequeue_item(q, i);
    }
    return peek || item.message != WmQuit;
}
