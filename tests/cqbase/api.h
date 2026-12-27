// Own hidden window only. Peek without removal, then use a blocking
// read only after a successful peek of the exact same message.
#include "../cabase/api.h"
API U GetCurrentThreadId(void);
API int PeekMessageA(Message *, H, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API int GetMessageA(Message *, H, U, U);
API Word DispatchMessageA(const Message *);
API int PostMessageA(H, U, Word, Word);
API int PostThreadMessageA(U, U, Word, Word);
API int PostThreadMessageW(U, U, Word, Word);
API U GetMessageTime(void);
enum { PostW = 1, ReadW = 2, DispatchW = 4, Thread = 8 };
static int inspect(Message *q, H h, U m, U flags, int remove) {
    return flags & ReadW ? PeekMessageW(q, h, m, m, remove) : PeekMessageA(q, h, m, m, remove);
}
static int take(Message *q, H h, U m, U flags) {
    return flags & ReadW ? GetMessageW(q, h, m, m) : GetMessageA(q, h, m, m);
}
static inline void sample(Message *q, H h) {
    note(q->hwnd == h);
    note(q->msg);
    both(q->wp);
    both(q->lp);
    note(q->time == GetMessageTime());
}
static inline void observe_queue(U class_mode, U flags) {
    H h = make_class(class_mode, 0);
    int thread = !!(flags & Thread);
    H filter = thread ? (H)~0ull : h, recipient = thread ? 0 : h;
    U tid = GetCurrentThreadId();
    Word wp = 0x3355779922446688ull, lp = 0x2103456789abcdefull;
    Message q = {0};
    OBS(inspect(&q, filter, Detail, flags, 0));
    if (thread) {
        OBS(flags & PostW ? PostThreadMessageW(tid, Detail, wp, lp)
                          : PostThreadMessageA(tid, Detail, wp, lp));
    } else {
        OBS(flags & PostW ? PostMessageW(h, Detail, wp, lp) : PostMessageA(h, Detail, wp, lp));
    }
    OBS(inspect(&q, filter, Detail, flags, 0));
    CHECK(q.msg == Detail && q.hwnd == recipient, 56);
    sample(&q, recipient);
    OBS(take(&q, filter, Detail, flags));
    sample(&q, recipient);
    OBS(flags & DispatchW ? DispatchMessageW(&q) : DispatchMessageA(&q));
    OBS(inspect(&q, filter, Detail, flags, 1));
    OBS(flags & PostW ? PostMessageW(h, WMChar, 'Z', 0x2c0001)
                      : PostMessageA(h, WMChar, 'Z', 0x2c0001));
    CHECK(inspect(&q, h, WMChar, flags, 0), 57);
    sample(&q, h);
    CHECK(inspect(&q, h, WMChar, flags, 1), 58);
    sample(&q, h);
    tracing = 1;
    OBS(flags & DispatchW ? DispatchMessageW(&q) : DispatchMessageA(&q));
    tracing = 0;
    OBS(inspect(&q, h, WMChar, flags, 1));
    PostQuitMessage(42);
    CHECK(inspect(&q, 0, 18, flags, 0), 59);
    OBS(take(&q, 0, 18, flags));
    sample(&q, 0);
    shutdown(h);
}
