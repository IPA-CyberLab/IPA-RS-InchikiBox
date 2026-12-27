// ANSI calls made to Unicode windows. The subclass observes the actual
// message type, the size it received, and the width of WM_SETTEXT data.
#include "../btnclass/api.h"
API int GetWindowTextLengthA(H);
API int GetWindowTextA(H, char *, int);
API int SetWindowTextA(H, const char *);
API int GetClassNameA(H, char *, int);
API U RealGetWindowClassA(H, char *, U);
API U GetDlgItemTextA(H, int, char *, int);
API int SetDlgItemTextA(H, int, const char *);
API Word SendMessageA(H, U, Word, Word);
API Word SendDlgItemMessageA(H, int, U, Word, Word);
enum { Root, Button, Label, Edit, Custom, Absent };
enum { Direct, ItemText, AnsiSend, AnsiSendItem, ClassText, ActualClass };
enum { Reading = 13, Writing = 12, Length = 14, FieldID = 23 };
static H root, target;
static Proc original;
static int trace;
static Word report(H h, U msg, Word w, Word l) {
    if (trace && (msg == Reading || msg == Writing || msg == Length)) {
        note(msg);
        note(w);
        note(l != 0);
        if (msg == Writing && l) {
            const W *s = (const W *)l;
            note(s[0]);
            note(s[0] ? s[1] : 0);
        }
    }
    return (h == target && original) ? CallWindowProcW(original, h, msg, w, l)
                                     : basic(h, msg, w, l);
}
static void setup_text(U kind) {
    root = open_view(report);
    CHECK(SetWindowTextW(root, L"Shinagawa"), 22);
    if (kind == Root)
        target = root;
    else if (kind == Absent)
        target = 0;
    else if (kind == Custom)
        target = add(root, FieldID, L"Shinagawa", 0, 0, 40, 16, 0, 0);
    else {
        target = ctrl(root, FieldID,
                      kind == Button  ? L"button"
                      : kind == Label ? L"static"
                                      : L"edit",
                      L"Shinagawa", 0);
        original = (Proc)SetWindowLongPtrW(target, WindowProc, (Word)report);
        CHECK(original, 23);
    }
    if (target)
        note(!!IsWindowUnicode(target));
}
static void read_text(U via, int capacity) {
    char text[24];
    for (U i = 0; i < sizeof text; i++)
        text[i] = '#';
    trace = 1;
    OBS(via == Direct         ? GetWindowTextA(target, text, capacity)
        : via == ItemText     ? GetDlgItemTextA(root, FieldID, text, capacity)
        : via == AnsiSend     ? SendMessageA(target, Reading, capacity, (Word)text)
        : via == AnsiSendItem ? SendDlgItemMessageA(root, FieldID, Reading, capacity, (Word)text)
        : via == ClassText    ? (U)GetClassNameA(target, text, capacity)
                              : RealGetWindowClassA(target, text, capacity));
    trace = 0;
    for (U i = 0; i < 16; i++)
        note((unsigned char)text[i]);
}
static inline void inspect_text(U kind, U via, int capacity) {
    setup_text(kind);
    if (kind != Absent && via < ClassText) {
        trace = 1;
        OBS(GetWindowTextLengthA(target));
        OBS(SendMessageA(target, Length, 0, 0));
        trace = 0;
    }
    read_text(via, capacity);
    finish_tree(root);
}
static inline void adjust_text(U kind, U via, const char *text) {
    setup_text(kind);
    trace = 1;
    OBS(via == Direct     ? SetWindowTextA(target, text)
        : via == ItemText ? SetDlgItemTextA(root, FieldID, text)
        : via == AnsiSend ? SendMessageA(target, Writing, 0, (Word)text)
                          : SendDlgItemMessageA(root, FieldID, Writing, 0, (Word)text));
    trace = 0;
    if (target) {
        W buffer[24];
        U n = GetWindowTextW(target, buffer, 24);
        note(n);
        for (U i = 0; i < n; i++)
            note(buffer[i]);
        read_text(Direct, 16);
    }
    finish_tree(root);
}
