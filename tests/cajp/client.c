#include "../cabase/api.h"
API U GetACP(void);
void start(void) {
    CHECK(GetACP() == 932, 45);
    aname = "\x93\xfa\x96\x7b"
            "Label";
    wname = L"日本Label";
    atitle = "\x93\xfa\x96\x7b"
             "A";
    wtitle = L"日本A";
    H h = make_class(Extended, 1);
    note(FindWindowW(wname, wtitle) == h);
    note(FindWindowA(aname, atitle) == h);
    char narrow[16];
    W wide[16];
    note(GetClassNameA(h, narrow, 16));
    for (U i = 0; i < 10; i++)
        note((unsigned char)narrow[i]);
    note(GetClassNameW(h, wide, 16));
    for (U i = 0; i < 8; i++)
        note(wide[i]);
    note(GetWindowTextLengthA(h));
    note(GetWindowTextLengthW(h));
    note(GetWindowTextA(h, narrow, 16));
    for (U i = 0; i < 6; i++)
        note((unsigned char)narrow[i]);
    note(GetWindowTextW(h, wide, 16));
    for (U i = 0; i < 4; i++)
        note(wide[i]);
    CHECK(SetWindowTextW(h, L"日本B"), 46);
    note(GetWindowTextA(h, narrow, 16));
    for (U i = 0; i < 6; i++)
        note((unsigned char)narrow[i]);
    CHECK(SetWindowTextA(h, atitle), 47);
    note(GetWindowTextW(h, wide, 16));
    note(equal(wide, wtitle));
    tracing = 1;
    SendMessageW(h, WMChar, 0x65e5, 0);
    tracing = 0;
    shutdown(h);
}
