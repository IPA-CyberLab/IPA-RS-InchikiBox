// CP932 日 = 93 FA, 本 = 96 7B. The callback records only WM_CHAR
// traffic. Each queue query is bounded and reports whether an item exists.
#include "../cqbase/api.h"
API U GetACP(void);
static void check_char(H h, int wide, int remove, int dispatch) {
    Message q;
    int found = inspect(&q, h, WMChar, wide ? ReadW : 0, remove);
    note(!!found);
    if (found) {
        note(q.wp);
        note(q.lp);
        if (dispatch)
            DispatchMessageA(&q);
    }
}
void start(void) {
    CHECK(GetACP() == 932, 60);
    H h = make_class(WideClass | WideCreate, 0);
    tracing = 1;
    SendMessageA(h, WMChar, 0x93, 1);
    SendMessageA(h, WMChar, 0xfa, 1);
    SendMessageA(h, WMChar, 0x96, 1);
    SendMessageA(h, WMChar, 0x7b, 1);
    note(PostMessageW(h, WMChar, 0x65e5, 2));
    check_char(h, 0, 0, 0);
    check_char(h, 0, 0, 0);
    check_char(h, 0, 1, 1);
    check_char(h, 0, 0, 0);
    check_char(h, 0, 1, 1);
    check_char(h, 0, 1, 0);
    note(PostMessageA(h, WMChar, 0x96, 3));
    check_char(h, 1, 0, 0);
    note(PostMessageA(h, WMChar, 0x7b, 3));
    check_char(h, 1, 1, 0);
    check_char(h, 1, 1, 0);
    note(PostMessageA(h, WMChar, 0xb6, 4));
    check_char(h, 1, 1, 0);
    note(PostMessageW(h, WMChar, 0xff76, 5));
    check_char(h, 0, 1, 1);
    check_char(h, 0, 1, 0);
    tracing = 0;
    shutdown(h);
}
