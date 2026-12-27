// Observe identity of message times, never ambient uptime. Separate the
// last dequeued message, posting and each observation by several ticks.
#include "../cqbase/api.h"
API void Sleep(U);
static void stamp(const Message *q, U earlier, U before) {
    U seen = GetMessageTime();
    note(q->msg);
    note(q->wp);
    note(!q->hwnd);
    note(q->time == earlier);
    note(q->time == before);
    note(seen == earlier);
    note(seen == before);
    note(q->time == seen);
}
static void quit_clock(U mode, int explicit_post, int remove) {
    H h = make_class(WideClass | WideCreate, 0);
    Message q = {0};
    CHECK(PostMessageW(h, Detail, 1, 0), 60);
    CHECK(inspect(&q, h, Detail, mode, 1), 61);
    U earlier = q.time;
    note(q.time == GetMessageTime());
    Sleep(40);
    if (explicit_post)
        CHECK(PostThreadMessageW(GetCurrentThreadId(), 18, 43, 0), 62);
    else
        PostQuitMessage(43);
    Sleep(40);
    CHECK(inspect(&q, 0, 18, mode, 0), 63);
    stamp(&q, earlier, earlier);
    U before = q.time;
    Sleep(40);
    CHECK(inspect(&q, 0, 18, mode, 0), 64);
    stamp(&q, earlier, before);
    before = q.time;
    Sleep(40);
    if (remove)
        CHECK(inspect(&q, 0, 18, mode, 1), 65);
    else
        CHECK(!take(&q, 0, 18, mode), 66);
    stamp(&q, earlier, before);
    note(!inspect(&q, 0, 18, mode, 1));
    shutdown(h);
}
