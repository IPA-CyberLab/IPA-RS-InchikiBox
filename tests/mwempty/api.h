// No foreground input, desktop dependency, or calls to another process.
// All the posted messages belong to the current test thread.
#include "../aqopen/api.h"
typedef struct {
    H hwnd;
    U id;
    Q wp, lp;
    U time, x, y, private_field;
} Msg;
_Static_assert(sizeof(Msg) == 48 && __builtin_offsetof(Msg, wp) == 16, "MSG64");
API U MsgWaitForMultipleObjects(U, const H *, int, U, U);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API U GetQueueStatus(U);
API int GetInputState(void);
API int WaitMessage(void);
API int PeekMessageW(Msg *, H, U, U, U);
API int GetMessageW(Msg *, H, U, U);
API int PostThreadMessageW(U, U, Q, Q);
API int PostMessageW(H, U, Q, Q);
API void PostQuitMessage(int);
API Q SetTimer(H, Q, U, H);
API int KillTimer(H, Q);
enum {
    First = 0x8032,
    Second = 0x8033,
    PostBit = 8,
    AllPost = 0x100,
    PostedMask = 0x108,
    Timer = 16,
    Keys = 1,
    AllInput = 0x4ff,
    All = 1,
    Alertable = 2,
    Available = 4
};
static U target;
static Msg message;
static H handles[2];
static inline void initialize(void) {
    target = GetCurrentThreadId();
    PeekMessageW(&message, 0, 0, 0, 0);
    GetQueueStatus(AllInput);
}
static inline void enq(U id, U tag) {
    CHECK(PostThreadMessageW(target, id, tag, tag + 100), 80);
}
static inline void snapshot(U mask) {
    SetLastError(0x1919);
    U value = GetQueueStatus(mask);
    note(value & 65535);
    note(value >> 16);
    note(GetLastError());
}
static inline void mark_result(U result) {
    U e = GetLastError();
    note(result);
    note(e);
}
static inline void check_wait(U n, U milliseconds, U mask, U flags) {
    SetLastError(0x2323);
    mark_result(MsgWaitForMultipleObjectsEx(n, n ? handles : 0, milliseconds, mask, flags));
}
static inline void legacy(U n, int all, U ms, U mask) {
    SetLastError(0x2323);
    mark_result(MsgWaitForMultipleObjects(n, n ? handles : 0, all, ms, mask));
}
static inline void inspect_queue(U low, U high, U flags) {
    SetLastError(0x2929);
    int present = PeekMessageW(&message, 0, low, high, flags);
    note(present);
    if (present) {
        note(message.hwnd == 0);
        note(message.id);
        note((U)message.wp);
        note((U)message.lp);
    }
}
static inline void peek(U remove) {
    inspect_queue(0, 0, remove);
}
static inline void posted(void) {
    enq(First, 27);
}
static inline void poll(U flags) {
    check_wait(0, 0, PostBit, flags);
}
static inline void single_event(int on) {
    handles[0] = mark(on);
}
static inline void event_state(void) {
    note(WaitForSingleObject(handles[0], 0));
}
static inline U notify_later(H p) {
    SleepEx(20, 0);
    if (p)
        CHECK(SetEvent(p), 83);
    else
        enq(Second, 72);
    return 55;
}
static inline H helper(H p) {
    H t = CreateThread(0, 0, notify_later, p, 0, 0);
    CHECK(t, 85);
    return t;
}
static inline void end_helper(H t) {
    joined(t);
    drop(t);
}
