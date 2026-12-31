// Inspect only this thread's own off-screen window and GUI queue.
#include "api.h"
typedef U D;
typedef H Q;
#include "../msipkg/report.h"
API U GetLastError(void);
API void SetLastError(U);
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static void state(H h, int ok) {
    U last = GetLastError();
    Info info = {.bytes = sizeof(Info)};
    Point point = {95, 96};
    CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &info), 4);
    field(!!ok);
    field(last);
    field(info.caret == h ? 1 : info.caret ? 2 : 0);
    field(info.flags & 1);
    field((W)info.rect.x);
    field((W)info.rect.y);
    field((W)info.rect.right);
    field((W)info.rect.bottom);
    field(!!GetCaretPos(&point));
    field((W)point.x);
    field((W)point.y);
}
#define STEP(c)                                                                                    \
    do {                                                                                           \
        SetLastError(73);                                                                          \
        state(h, (c));                                                                             \
    } while (0)
void start(void) {
    H h = popup(-172, -152);
    ShowWindow(h, 8);
    field(!!GetCaretBlinkTime());
    STEP(ShowCaret(h));
    STEP(CreateCaret(h, 0, 2, 7));
    STEP(SetCaretPos(4, 6));
    STEP(ShowCaret(0));
    STEP(HideCaret(h));
    STEP(HideCaret(0));
    STEP(ShowCaret(h));
    STEP(ShowCaret(h));
    STEP(CreateCaret(h, (H)1, 3, 5));
    STEP(SetCaretPos(-1, -2));
    STEP(ShowCaret(h));
    STEP(DestroyCaret());
    STEP(DestroyCaret());
    STEP(SetCaretPos(2, 3));
    CHECK(DestroyWindow(h), 5);
    finish(0);
}
