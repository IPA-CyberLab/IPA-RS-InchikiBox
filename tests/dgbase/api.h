// All input is passed in our own MSG. The current thread's keyboard
// state is restored and no input is sent to another process.
#include "../btnclass/api.h"
API int IsDialogMessageW(H, Message *);
API int IsDialogMessageA(H, Message *);
API int GetKeyboardState(unsigned char *);
API int SetKeyboardState(unsigned char *);
enum {
    Backwards = 1,
    UseAnsi = 2,
    RootTarget = 4,
    NoTarget = 8,
    NoDefault = 16,
    LockOk = 32,
    LockCancel = 64,
    TellDefault = 128,
    LockName = 256,
    RootFocus = 512,
    TrackControls = 1024,
    StopOnCode = 2048,
    CustomMessage = 0x8054
};
enum {
    Accept = 1,
    Reject = 2,
    Editor = 3,
    Toggle = 4,
    First = 5,
    Last = 6,
    Caption = 7,
    KeyRelay = 8
};
static H root, controls[9];
static Proc real[9];
static Message packet;
static U logging, behavior, wanted;
static U identify(H h) {
    if (!h)
        return 0;
    if (h == root)
        return 10;
    for (U i = 1; i < COUNT(controls); i++)
        if (controls[i] == h)
            return i;
    return 99;
}
static Word parent_dialog(H h, U m, Word w, Word l) {
    if (logging) {
        if (m == Command) {
            note(m);
            note(w);
            note(identify((H)l));
            return 0;
        }
        if (m == 0x400 || m == 0x401 || m == 0x28 || m == DlgCode || m == CustomMessage) {
            note(m);
            note(m == 0x28 && l ? identify((H)w) : w);
            note(m == DlgCode ? l == (Word)&packet : l);
            if (m == 0x400 && (behavior & TellDefault))
                return 0x534b0000 | Reject;
            if (m == CustomMessage)
                return 1;
        }
    }
    return basic(h, m, w, l);
}
static Word log_item(H h, U m, Word w, Word l) {
    U i = identify(h);
    CHECK(i && i < COUNT(real) && real[i], 61);
    if (logging && (m == DlgCode || m == 7 || m == 8 || m == Click || m == SetStyle || m == 0xb1 ||
                    (m >= 256 && m <= 262) || m == CustomMessage)) {
        note(i << 16 | m);
        if (m == DlgCode) {
            note(((U)w & 0xffff) | ((l == (Word)&packet ? 1 : l ? 2 : 0) << 16));
            if (i == KeyRelay && wanted) {
                if (behavior & StopOnCode)
                    CHECK(DestroyWindow(h), 62);
                return wanted;
            }
        } else if (m == 7 || m == 8)
            note(identify((H)w));
        else {
            note(w);
            if (m == 0xb1 || m == SetStyle)
                note(l);
        }
    }
    return CallWindowProcW(real[i], h, m, w, l);
}
static void fill_controls(void) {
    U normal = Visible | Tab;
    controls[Accept] =
        ctrl(root, Accept, L"button", L"実行(&G)",
             normal | Group | (!(behavior & NoDefault)) | ((behavior & LockOk) ? Disable : 0));
    controls[Reject] = ctrl(root, Reject, L"button", L"取消(&C)",
                            normal | ((behavior & LockCancel) ? Disable : 0));
    controls[Caption] = ctrl(root, Caption, L"static", L"名前(&N)", Visible);
    controls[Editor] =
        ctrl(root, Editor, L"edit", L"海辺", normal | 0x80 | ((behavior & LockName) ? Disable : 0));
    controls[Toggle] = ctrl(root, Toggle, L"button", L"印(&M)", normal | 3);
    controls[First] = ctrl(root, First, L"button", L"朝(&A)", normal | Group | 9);
    controls[Last] = ctrl(root, Last, L"button", L"夜(&B)", Visible | 9);
    controls[KeyRelay] = add(root, KeyRelay, L"独自", 4, 5, 25, 15, normal | Group, 0);
    msg(controls[First], SetCheck, 1);
    if (behavior & TrackControls)
        for (U i = 1; i < COUNT(real); i++) {
            real[i] = (Proc)SetWindowLongPtrW(controls[i], WindowProc, (Word)log_item);
            CHECK(real[i], 63);
        }
}
static inline void navigate(U index, U m, U key, U flags, U code) {
    behavior = flags;
    wanted = code;
    root = open_view(parent_dialog);
    fill_controls();
    ShowWindow(root, 1);
    H from = index ? controls[index] : root;
    SetFocus(flags & RootFocus ? root : from);
    unsigned char saved[256], current[256];
    CHECK(GetKeyboardState(saved), 64);
    for (U i = 0; i < 256; i++)
        current[i] = 0;
    if (flags & Backwards)
        current[16] = current[160] = 128;
    CHECK(SetKeyboardState(current), 65);
    note(identify(GetFocus()));
    packet.hwnd = flags & NoTarget ? 0 : flags & RootTarget ? root : from;
    packet.msg = m;
    packet.wp = key;
    packet.lp = (m == 262 || m == 260) ? 0x20000001 : 1;
    logging = 1;
    OBS(flags & UseAnsi ? IsDialogMessageA(root, &packet) : IsDialogMessageW(root, &packet));
    logging = 0;
    CHECK(SetKeyboardState(saved), 66);
    note(identify(packet.hwnd));
    note(packet.msg);
    note(packet.wp);
    note(packet.lp);
    note(identify(GetFocus()));
    note(pressed(controls[First]));
    note(pressed(controls[Last]));
    note(check(controls[Toggle]));
    note(style(controls[Accept]) & 15);
    note(style(controls[Reject]) & 15);
    note(msg(controls[Editor], 0xb0, 0));
    note(GetWindowTextLengthW(controls[Editor]));
    note(IsWindow(controls[KeyRelay]) != 0);
    Message result;
    int copied = PeekMessageW(&result, 0, 256, 262, 1);
    note(copied);
    if (copied) {
        note(identify(result.hwnd));
        note(result.msg);
        note(result.wp);
    }
    finish_tree(root);
}
