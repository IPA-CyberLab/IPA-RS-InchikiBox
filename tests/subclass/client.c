#include "../classes/api.h"
static Proc previous, another;
static U trace;
static Word base(H h, U m, Word w, Word l) {
    if (m == Detail || m == Other) {
        trace = 10 * trace + 1;
        return (l ^ w) + m;
    }
    return DefWindowProcW(h, m, w, l);
}
static Word one(H h, U m, Word w, Word l) {
    if (m == Detail || m == Other) {
        trace = 10 * trace + 2;
        Word result = CallWindowProcW(previous, h, m, w + 5, l - 3);
        trace = 10 * trace + 3;
        return result + 0xabcdef0000000000ull;
    }
    if (m == 2 || m == 130)
        trace = trace * 10 + (m == 2 ? 8 : 9);
    return CallWindowProcW(previous, h, m, w, l);
}
static Word two(H h, U m, Word w, Word l) {
    if (m == Detail) {
        trace = 10 * trace + 4;
        Word first = SendMessageW(h, Other, l, w);
        trace = 10 * trace + 5;
        return first ^ CallWindowProcW(another, h, m, w, l);
    }
    if (m == Other)
        trace = 10 * trace + 6;
    return CallWindowProcW(another, h, m, w, l);
}
static void send(H h) {
    trace = 0;
    both(SendMessageW(h, Detail, 0x234567812345678ull, 0x7654321876543210ull));
    note(trace);
    note(GetWindowLongPtrW(h, WindowProc) == (Word)base);
    note(GetWindowLongPtrW(h, WindowProc) == (Word)one);
    note(GetWindowLongPtrW(h, WindowProc) == (Word)two);
    note(GetClassLongPtrW(h, ClassProc) == (Word)base);
}
void start(void) {
    const W *name = L"Inchiki継承";
    setup(name, base, 0, 0);
    H h = make(name);
    CHECK(h, 2);
    send(h);
    SetLastError(MARK);
    previous = (Proc)SetWindowLongPtrW(h, WindowProc, (Word)one);
    note(GetLastError());
    CHECK(previous, 3);
    note(previous == base);
    send(h);
    another = (Proc)SetWindowLongPtrW(h, WindowProc, (Word)two);
    CHECK(another, 4);
    note(another == one);
    send(h);
    OBS(SetWindowLongPtrW(h, WindowProc, (Word)another) == (Word)two);
    send(h);
    trace = 0;
    CHECK(DestroyWindow(h), 5);
    note(trace);
    h = make(name);
    CHECK(h, 6);
    send(h);
    CHECK(DestroyWindow(h), 7);
    done();
}
