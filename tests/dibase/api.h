// Only dialogs created by this process. A modal test always requests
// termination at initialization or posts a private closing message.
#include "../btnclass/api.h"
API H CreateDialogParamW(H, const W *, H, Proc, Word);
API H CreateDialogIndirectParamW(H, const void *, H, Proc, Word);
API Word DialogBoxParamW(H, const W *, H, Proc, Word);
API Word DialogBoxIndirectParamW(H, const void *, H, Proc, Word);
API Word DefDlgProcW(H, U, Word, Word);
API int EndDialog(H, Word);
API U GetDialogBaseUnits(void);
API int MapDialogRect(H, Rect *);
API int IsDialogMessageW(H, Message *);
enum { InitDialog = 0x110, DefaultId = 0x400, SetDefaultId, NextControl = 0x28 };
#define INIT_VALUE 0x1122334455667788ull
#define END_VALUE 0x123456789abcdef0ull
// Standard, aligned control records with ordinal classes, unlike
// llvm-rc's string-valued CONTROL declarations in the two PE resources.
static const W __declspec(align(4)) indirect[] = {
    0x80,   0x80c8, 0, 0, 2,  16, 12, 174, 90,     0,      0,     L'確', L'認', 0, 1,
    0x5001, 0,      0, 6, 56, 68, 19, 31,  0xffff, 0x80,   L'送', L'信', 0,     0, 0,
    0,      0x5001, 0, 0, 82, 56, 68, 19,  2,      0xffff, 0x80,  L'戻', L'る', 0, 0};
static const W
    __declspec(align(4)) empty_box[] = {0, 0x80c8, 0, 0, 0, 9, 12, 100, 50, 0, 0, L'確', L'認', 0};
static U mode, count, initial, destroyed, nonclient, commands, command;
static H created;
static U child_id(H h, H child) {
    return !child ? 0 : child == h ? 0xffff : (U)GetDlgCtrlID(child);
}
static Word receive(H h, U m, Word w, Word l) {
    if (m == InitDialog) {
        count++;
        created = h;
        initial = child_id(h, (H)w);
        CHECK(l == INIT_VALUE, 42);
        if (mode == 9)
            return 0;
        if (mode == 10) {
            SetFocus(GetDlgItem(h, 2));
            return 0;
        }
        if (mode == 11) {
            CHECK(EndDialog(h, END_VALUE), 43);
            note(IsWindow(h));
        } else if (mode >= 12 && mode <= 14) {
            if (mode == 13)
                CHECK(PostMessageW(h, 256, 13, 1), 44);
            if (mode == 14)
                CHECK(PostMessageW(h, 256, 27, 1), 45);
            CHECK(PostMessageW(h, Detail, 0, 0), 46);
        }
        return 1;
    }
    if (m == Command) {
        if (!(w >> 16)) {
            command = w;
            commands++;
            if (mode == 13 || mode == 14)
                CHECK(EndDialog(h, END_VALUE + command), 47);
            return 1;
        }
    }
    if (m == Detail) {
        if (mode >= 12 && mode <= 14) {
            CHECK(EndDialog(h, END_VALUE + 1), 48);
            return 1;
        }
        SetWindowLongPtrW(h, 0, w ^ l);
        return 1;
    }
    if (m == Other)
        return 0x5a;
    if (m == 2)
        destroyed++;
    if (m == 130)
        nonclient++;
    return 0;
}
static void units(H h) {
    note(GetDialogBaseUnits());
    Rect r = {-3, -7, 4, 8};
    note(MapDialogRect(h, &r));
    note(r.x);
    note(r.y);
    note(r.right);
    note(r.bottom);
    r = (Rect){0, 0, 174, 90};
    note(MapDialogRect(h, &r));
    note(r.right);
    note(r.bottom);
    CHECK(GetClientRect(h, &r), 50);
    note(r.right);
    note(r.bottom);
    CHECK(GetWindowRect(h, &r), 51);
    note(r.x);
    note(r.y);
    note(r.right - r.x);
    note(r.bottom - r.y);
    Point p = {0, 0};
    CHECK(ClientToScreen(h, &p), 52);
    U ids[] = {10, 11, 31, 2};
    for (U i = 0; i < COUNT(ids); i++) {
        H c = GetDlgItem(h, ids[i]);
        note(c != 0);
        if (!c)
            continue;
        CHECK(GetWindowRect(c, &r), 53);
        note(r.x - p.x);
        note(r.y - p.y);
        note(r.right - r.x);
        note(r.bottom - r.y);
        note(GetWindowLongW(c, -16));
        note(GetWindowLongW(c, -20));
        W text[16];
        U n = GetDlgItemTextW(h, ids[i], text, 16);
        note(n);
        note(n ? text[0] : 0);
    }
}
static void metadata(H h) {
    W buffer[32];
    note(GetClassNameW(h, buffer, 32));
    for (int i = 0; i < 6; ++i)
        note(buffer[i]);
    note(GetClassLongW(h, -32));
    note(GetClassLongW(h, -26));
    note(GetClassLongW(h, -18));
    ClassEx info = {.size = sizeof info};
    note(GetClassInfoExW(0, L"#32770", &info));
    note(info.style);
    note(info.classBytes);
    note(info.windowBytes);
    note(GetWindowTextW(h, buffer, 32));
    note(buffer[0]);
    note(GetWindowLongW(h, -16));
    note(GetWindowLongW(h, -20));
    note(GetWindowLongPtrW(h, 8) == (Word)receive);
    note(GetWindowLongPtrW(h, -6) == (Word)owner());
    both(GetWindowLongPtrW(h, 16));
    both(SetWindowLongPtrW(h, 16, INIT_VALUE));
    both(GetWindowLongPtrW(h, 16));
    both(SendMessageW(h, Detail, INIT_VALUE, END_VALUE));
    both(GetWindowLongPtrW(h, 0));
    both(SendMessageW(h, Other, 3, 4));
    both(DefDlgProcW(h, Detail, 17, 9));
}
static void inspect_focus(H h) {
    note(child_id(h, GetFocus()));
    note(SendMessageW(h, DefaultId, 0, 0));
    U ids[] = {31, 2};
    for (U i = 0; i < 2; i++) {
        H c = GetDlgItem(h, ids[i]);
        note(c ? SendMessageW(c, DlgCode, 0, 0) : 0);
    }
}
static inline void example(U source, U action) {
    mode = action;
    const W *name = source == 0 ? ATOM(301) : source == 1 ? L"SHIPPING" : ATOM(302);
    const W *mem = source == 2 ? indirect : empty_box;
    int direct = source == 0 || source == 1 || source == 3;
    if (mode >= 11 && mode <= 14) {
        Word ret = direct ? DialogBoxParamW(owner(), name, 0, receive, INIT_VALUE)
                          : DialogBoxIndirectParamW(owner(), mem, 0, receive, INIT_VALUE);
        both(ret);
        note(IsWindow(created));
    } else {
        H h = direct ? CreateDialogParamW(owner(), name, 0, receive, INIT_VALUE)
                     : CreateDialogIndirectParamW(owner(), mem, 0, receive, INIT_VALUE);
        CHECK(h && h == created, 41);
        note(IsWindowVisible(h));
        if (!mode)
            metadata(h);
        else if (mode == 1)
            units(h);
        else {
            inspect_focus(h);
            if (mode == 2)
                note(SendMessageW(h, SetDefaultId, 2, 0));
            if (mode == 3)
                note(SendMessageW(h, NextControl, 0, 0));
            if (mode == 4)
                note(SendMessageW(h, NextControl, (Word)GetDlgItem(h, 2), 1));
            if (mode == 5)
                note(SendMessageW(h, NextControl, 1, 0));
            if (mode >= 6 && mode <= 8) {
                Message msg = {.hwnd = GetDlgItem(h, 11),
                               .msg = 256,
                               .wp = mode == 6   ? 13
                                     : mode == 7 ? 27
                                                 : 9,
                               .lp = 1};
                note(IsDialogMessageW(h, &msg));
            }
            inspect_focus(h);
        }
        CHECK(DestroyWindow(h), 54);
        note(IsWindow(h));
    }
    note(count);
    note(initial);
    note(commands);
    note(command);
    note(destroyed);
    note(nonclient);
    done();
}
