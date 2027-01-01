// Japanese CP932 and UTF-16 round trips, object lifetime and nested calls.
#include "../imfont/api.h"
API U GetLastError(void);
API H ImmAssociateContext(H, H);
static H root, original, custom, replacement;
static U phase, calls;
static const WideFont wide = {{-24, 0, 0, 0, 700, 0, 1, 0, 128, 0, 0, 0, 0}, L"日本"};
static AnsiFont narrow = {{18, 9, 0, 0, 400, 1, 0, 1, 128, 0, 0, 0, 0}, "\x93\xfa\x96\x7b"};
static int initial(H ic) {
    WideFont w;
    AnsiFont a;
    if (!ImmGetCompositionFontW(ic, &w) || !ImmGetCompositionFontA(ic, &a))
        return 0;
    if (w.p.height != 16 || a.p.height != 16 || w.p.width != 8 || a.p.width != 8 ||
        w.p.weight != 400 || a.p.weight != 400 || a.p.charset != 128 || w.p.charset != 128)
        return 0;
    for (U i = 0; i < 32; i++) {
        U expected = i < 4 ? (Byte) "IB16"[i] : 0;
        if (w.name[i] != expected || (Byte)a.name[i] != expected)
            return 0;
    }
    return 1;
}
static void verify(H ic, int height) {
    struct {
        WideFont w;
        U after;
    } w;
    struct {
        AnsiFont a;
        U after;
    } a;
    w.after = a.after = 0x30681;
    CHECK(ImmGetCompositionFontW(ic, &w.w) && ImmGetCompositionFontA(ic, &a.a), 21);
    CHECK(w.after == 0x30681 && a.after == w.after, 22);
    CHECK(w.w.p.height == height && w.w.p.charset == 128 && a.a.p.height == height, 23);
    CHECK(w.w.name[0] == 0x65e5 && w.w.name[1] == 0x672c && !w.w.name[2], 24);
    const Byte *p = (const Byte *)a.a.name;
    CHECK(p[0] == 0x93 && p[1] == 0xfa && p[2] == 0x96 && p[3] == 0x7b && !p[4], 25);
}
static Word proc(H hwnd, U msg, Word w, Word l) {
    if (msg != 0x282 || w != 10)
        return DefWindowProcW(hwnd, msg, w, l);
    CHECK(hwnd == root && !l && phase && ++calls <= 3, 26);
    if (phase == 1) {
        verify(original, -24);
        phase = 2;
        CHECK(ImmSetCompositionFontA(original, &narrow) && calls == 2, 27);
        verify(original, 18);
    } else if (phase == 2) {
        verify(original, 18);
    } else {
        verify(custom, -24);
        CHECK(ImmAssociateContext(root, original) == custom && ImmDestroyContext(custom), 28);
        replacement = ImmCreateContext();
        CHECK(replacement && replacement != custom, 29);
    }
    return 0;
}
void start(void) {
    Class c = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"IbInputFont"};
    CHECK(RegisterClassW(&c), 1);
    root = CreateWindowExW(0, c.name, c.name, 0x80000000, 0, 0, 144, 84, 0, 0, c.instance, 0);
    CHECK(root, 2);
    SetFocus(root);
    original = ImmGetContext(root);
    WideFont copy;
    CHECK(original && initial(original) && !calls, 3);
    phase = 1;
    CHECK(ImmSetCompositionFontW(original, &wide) && calls == 2, 4);
    phase = 0;
    narrow.name[0] = 'B';
    narrow.p.height = 99;
    verify(original, 18);
    narrow.p.height = 18;
    narrow.name[0] = (char)0x93;
    narrow.name[1] = 0;
    CHECK(!ImmSetCompositionFontA(original, &narrow) && GetLastError() == 1113, 5);
    copy = wide;
    copy.name[0] = 0xd800;
    CHECK(!ImmSetCompositionFontW(original, &copy) && GetLastError() == 1113, 6);
    copy = wide;
    copy.p.height = 65;
    CHECK(!ImmSetCompositionFontW(original, &copy) && GetLastError() == 50, 7);
    CHECK(!ImmGetCompositionFontA(original, 0) && GetLastError() == 87, 8);
    CHECK(!ImmSetCompositionFontW(original, 0) && GetLastError() == 87, 9);
    verify(original, 18);
    custom = ImmCreateContext();
    CHECK(custom && initial(custom) && ImmSetCompositionFontW(custom, &wide) && calls == 2, 10);
    verify(custom, -24);
    CHECK(ImmAssociateContext(root, custom) == original, 11);
    phase = 3;
    CHECK(ImmSetCompositionFontW(custom, &wide) && calls == 3, 12);
    phase = 0;
    CHECK(!ImmGetCompositionFontW(custom, &copy) && GetLastError() == 6, 13);
    CHECK(initial(replacement) && ImmDestroyContext(replacement), 14);
    verify(original, 18);
    CHECK(ImmReleaseContext(root, original) && !ImmGetCompositionFontW(original, &copy) &&
              GetLastError() == 6,
          15);
    CHECK(DestroyWindow(root), 16);
    ExitProcess(0);
}
