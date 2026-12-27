API Word DialogBoxParamW(H, const W *, H, Proc, Word);
API int EndDialog(H, Word);
API Word CallWindowProcW(Proc, H, U, Word, Word);
API int GetDlgCtrlID(H);
#define CLOSED 0x4578697400001234ull
// The application owns the Ctrl+S shortcut. A modal dialog has no
// private TranslateAccelerator loop, so subclass the keyboard targets.
static Proc original[Send - Product + 1];
static Word field(H h, U m, Word w, Word l) {
    U id = GetDlgCtrlID(h);
    CHECK(id >= Product && id <= Send, 61);
    if (m == 256 && w == 'S' && GetKeyState(17) < 0) {
        SendMessageW(GetDlgItem(window, Save), Click, 0, 0);
        return 0;
    }
    if (m == 258 && w == 19)
        return 0;
    return CallWindowProcW(original[id - Product], h, m, w, l);
}
static void keyboard_targets(void) {
    for (U id = Product; id <= Send; id++) {
        H c = GetDlgItem(window, id);
        original[id - Product] = (Proc)SetWindowLongPtrW(c, -4, (Word)field);
        CHECK(original[id - Product], 62);
    }
}
