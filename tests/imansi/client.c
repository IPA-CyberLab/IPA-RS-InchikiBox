// Private CP932 desktop. A double-byte IME character is one packed
// message. Its ordinary ANSI WM_CHAR representation has two deliveries.
#include "../editor/windows.h"
typedef struct {
    U style;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, background;
    const char *menu, *name;
} AnsiClass;
API W RegisterClassA(const AnsiClass *);
API H CreateWindowExA(U, const char *, const char *, U, int, int, int, int, H, H, H, H);
API Word DefWindowProcA(H, U, Word, Word);
API Word SendMessageW(H, U, Word, Word);
API Word SendMessageA(H, U, Word, Word);
API int PostMessageA(H, U, Word, Word);
API int PeekMessageA(Message *, H, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API Word DispatchMessageA(const Message *);
API U GetLastError(void);
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmNotifyIME(H, U, U, U);
#define CHECK(c, n)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
enum { Ime = 0x286, Char = 0x102 };
static U packed[8], p, chars[16], n;
static Word narrow(H h, U m, Word w, Word l) {
    if (m == Ime) {
        CHECK(p < 8, 30);
        packed[p++] = w;
    }
    if (m == Char) {
        CHECK(n < 16, 31);
        chars[n++] = w;
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}
static Word wide(H h, U m, Word w, Word l) {
    if (m == Ime) {
        CHECK(p < 8, 32);
        packed[p++] = w;
    }
    return DefWindowProcW(h, m, w, l);
}
static void receive(H h, U expected) {
    Message m;
    CHECK(PeekMessageA(&m, h, Char, Char, 0) && m.wp == expected && m.lp == 1, 10);
    CHECK(PeekMessageA(&m, h, Char, Char, 1) && m.wp == expected && m.lp == 1, 11);
    DispatchMessageA(&m);
}
static void notify(H h, U expected) {
    Message m;
    CHECK(PeekMessageA(&m, h, 0x10d, 0x282, 1) && m.msg == expected, 12);
    DispatchMessageA(&m);
}
void start(void) {
    H ins = GetModuleHandleW(0);
    AnsiClass a = {0, narrow, 0, 0, ins, 0, 0, 0, 0, "ImeA"};
    Class u = {0, wide, 0, 0, ins, 0, 0, 0, 0, L"ImeW"};
    CHECK(RegisterClassA(&a) && RegisterClassW(&u), 1);
    H h = CreateWindowExA(0, a.name, "", 0x80000000, 0, 0, 128, 48, 0, 0, ins, 0);
    H w = CreateWindowExW(0, u.name, L"", 0x40000000, 0, 0, 70, 20, h, (H)1, ins, 0);
    CHECK(h && w, 2);
    Message m;
    SendMessageW(h, Ime, 0x65e5, 1);
    CHECK(p == 1 && packed[0] == 0x93fa, 3);
    receive(h, 0x93);
    receive(h, 0xfa);
    SendMessageA(w, Ime, 0x967b, 2);
    CHECK(p == 2 && packed[1] == 0x672c, 4);
    CHECK(PeekMessageW(&m, w, Char, Char, 1) && m.wp == 0x672c && m.lp == 1, 5);
    CHECK(PostMessageA(h, Ime, 0x93fa, 3), 6);
    CHECK(PeekMessageW(&m, h, Ime, Ime, 0) && m.wp == 0x65e5, 7);
    CHECK(PeekMessageA(&m, h, Ime, Ime, 1) && m.wp == 0x93fa && m.lp == 3, 8);
    DispatchMessageA(&m);
    receive(h, 0x93);
    receive(h, 0xfa);
    CHECK(!PostMessageA(h, Ime, 0x81, 1) && GetLastError() == 1113, 9);
    CHECK(!PeekMessageA(&m, h, Ime, Ime, 1) && p == 3 && n == 4, 13);
    H im = ImmGetContext(h);
    CHECK(im && ImmSetOpenStatus(im, 1), 14);
    notify(h, 0x282);
    CHECK(ImmSetCompositionStringW(im, 9, L"日本A", 6, 0, 0), 15);
    notify(h, 0x10d);
    notify(h, 0x10f);
    CHECK(ImmNotifyIME(im, 0x15, 1, 0), 16);
    notify(h, 0x10f);
    notify(h, 0x10e);
    CHECK(p == 6 && packed[3] == 0x93fa && packed[4] == 0x967b && packed[5] == 'A', 17);
    receive(h, 0x93);
    receive(h, 0xfa);
    receive(h, 0x96);
    receive(h, 0x7b);
    receive(h, 'A');
    CHECK(n == 9 && chars[4] == 0x93 && chars[5] == 0xfa && chars[6] == 0x96 && chars[7] == 0x7b &&
              chars[8] == 'A',
          18);
    CHECK(!PeekMessageA(&m, h, Char, Char, 1), 19);
    CHECK(ImmReleaseContext(h, im) && DestroyWindow(h), 20);
    ExitProcess(0);
}
