// Self-authored input only, with the runtime's own IME. Use EDIT's
// actual commit path. No change to any host input context.
#include "../caret/api.h"
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmSetCompositionStringA(H, U, const void *, U, const void *, U);
API int ImmGetCompositionStringA(H, U, void *, U);
API int ImmNotifyIME(H, U, U, U);
API U ImmGetCandidateListW(H, U, void *, U);
API int PeekMessageW(Message *, H, U, U, U);
API H SetFocus(H);
API U GetLastError(void);
static H im, edit;
enum {
    SetString = 9,
    Composition = 8,
    Reading = 1,
    Cursor = 128,
    Delta = 256,
    Result = 2048,
    Start = 0x10d,
    End = 0x10e,
    Update = 0x10f,
    Notify = 0x282,
    Action = 0x15
};
static void expect(U message, U key, U detail) {
    Message m;
    CHECK(PeekMessageW(&m, edit, Start, Notify, 1), 10);
    CHECK(m.hwnd == edit && m.msg == message && m.wp == key && (m.lp & detail) == detail, 11);
    DispatchMessageW(&m);
}
static void idle(void) {
    Message m;
    CHECK(!PeekMessageW(&m, edit, Start, Notify, 1), 12);
}
static U length(const W *s) {
    U n = 0;
    while (s[n])
        n++;
    return n;
}
static void text(U field, const W *s) {
    W out[65];
    U n = length(s);
    CHECK(n <= 64, 13);
    out[n] = 0x3333;
    CHECK(ImmGetCompositionStringW(im, field, out, sizeof out) == (int)(2 * n), 14);
    CHECK(out[n] == 0x3333, 15);
    for (U j = 0; j < n; ++j)
        CHECK(out[j] == s[j], 16);
}
static void content(const W *s) {
    W out[68];
    U n = length(s);
    CHECK(GetWindowTextW(edit, out, 68) == (int)n, 17);
    for (U j = 0; j <= n; ++j)
        CHECK(out[j] == s[j], 18);
}
static void direct_pair(void) {
    W value[] = {0x65e5, 0x672c, '!'};
    Point a, b;
    CHECK(GetCaretPos(&a), 19);
    CHECK(ImmSetCompositionStringW(im, SetString, value, 4, L"にほん", 6), 20);
    value[0] = 'X';
    expect(Start, 0, 0);
    expect(Update, 0, Composition | Reading | Cursor | Delta);
    CHECK(GetCaretPos(&b) && b.x > a.x && b.y == a.y, 21);
    text(Composition, L"日本");
    text(Reading, L"にほん");
    CHECK(ImmGetCompositionStringW(im, Cursor, 0, 0) == 2, 22);
    CHECK(ImmGetCompositionStringA(im, Cursor, 0, 0) == 4, 23);
    content(L"");
    CHECK(ImmNotifyIME(im, Action, 1, 0), 24);
    expect(Update, 0, Result);
    expect(End, 0, 0);
    text(Result, L"日本");
    text(512, L"にほん");
    content(L"日本");
    idle();
}
static void recompose(void) {
    // The CP932 bytes for the reading きょう, with an unused byte after it.
    const unsigned char reading[] = {0x82, 0xab, 0x82, 0xe5, 0x82, 0xa4, 0x81};
    CHECK(ImmSetCompositionStringA(im, SetString, 0, 0, reading, 6), 26);
    expect(Start, 0, 0);
    expect(Update, 0, Composition | Reading);
    text(Reading, L"きょう");
    text(Composition, L"きょう");
    CHECK(ImmNotifyIME(im, Action, 2, 0), 27);
    expect(Notify, 5, 1);
    expect(Update, 0, Composition);
    text(Composition, L"今日");
    U list[32];
    CHECK(ImmGetCandidateListW(im, 0, list, sizeof list) && list[2] == 3 && !list[3], 28);
    CHECK(ImmNotifyIME(im, 0x12, 0, 1), 29);
    expect(Notify, 3, 1);
    expect(Update, 0, Composition);
    text(Composition, L"キョウ");
    CHECK(ImmSetCompositionStringW(im, SetString, L"キョウは", 8, 0, 0), 30);
    expect(Notify, 4, 1);
    expect(Update, 0, Composition | Delta);
    CHECK(ImmGetCompositionStringW(im, Delta, 0, 0) == 3 &&
              ImmGetCompositionStringA(im, Delta, 0, 0) == 6,
          31);
    CHECK(!ImmGetCandidateListW(im, 0, list, sizeof list), 32);
    text(Composition, L"キョウは");
    CHECK(ImmNotifyIME(im, Action, 4, 0), 33);
    expect(Update, 0, 0);
    expect(End, 0, 0);
    CHECK(ImmGetCompositionStringW(im, Composition, 0, 0) == -1, 34);
    content(L"日本");
    idle();
}
static void invalid(void) {
    W longtext[66];
    for (U i = 0; i < 65; i++)
        longtext[i] = 0x3042;
    longtext[65] = 0;
    CHECK(ImmSetCompositionStringW(im, SetString, longtext, 130, 0, 0), 35);
    expect(Start, 0, 0);
    expect(Update, 0, Composition);
    longtext[64] = 0;
    text(Composition, longtext);
    W surrogate = 0xd800;
    CHECK(!ImmSetCompositionStringW(im, SetString, &surrogate, 2, 0, 0) && GetLastError() == 1113,
          36);
    CHECK(!ImmSetCompositionStringW(im, SetString, longtext, 1, 0, 0) && GetLastError() == 87, 37);
    CHECK(!ImmSetCompositionStringW(im, SetString, 0, 0, 0, 0) && GetLastError() == 87, 38);
    CHECK(!ImmSetCompositionStringW(im, SetString, 0, 4, L"にほん", 6) && GetLastError() == 87, 39);
    CHECK(!ImmSetCompositionStringW(im, 0x24, L"にほん", 6, 0, 0) && GetLastError() == 50, 40);
    CHECK(!ImmSetCompositionStringA(im, SetString, "x", 1, "\x82", 1) && GetLastError() == 1113,
          41);
    text(Composition, longtext);
    idle();
    CHECK(ImmSetCompositionStringA(im, SetString, "abc", 3, 0, 0), 42);
    expect(Update, 0, Composition);
    text(Composition, L"abc");
    CHECK(ImmNotifyIME(im, Action, 1, 0), 43);
    expect(Update, 0, Result);
    expect(End, 0, 0);
    content(L"日本abc");
}
void start(void) {
    H root = popup(5, 5);
    edit = CreateWindowExW(0, L"Edit", L"", 0x50000080, 1, 1, 78, 28, root, (H)1,
                           GetModuleHandleW(0), 0);
    CHECK(edit, 2);
    ShowWindow(root, 8);
    SetFocus(edit);
    im = ImmGetContext(edit);
    CHECK(im && ImmSetOpenStatus(im, 1), 3);
    expect(Notify, 8, 0);
    direct_pair();
    recompose();
    invalid();
    CHECK(ImmReleaseContext(edit, im), 4);
    CHECK(!ImmSetCompositionStringW(im, SetString, L"に", 2, 0, 0) && GetLastError() == 6, 5);
    CHECK(DestroyWindow(root), 6);
    ExitProcess(0);
}
