// An original CRT-free Windows application. It owns the text, command
// handling, and all layout. The runtime sees normal IMM, GDI and file I/O.
#include "windows.h"
#define CHECK(test, code)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
enum { Limit = 64 };
static Class wc;
static Message message;
static W note[Limit + 1], composition[Limit];
static U length, pending;
static const W *state = L"入力";
static void fill(H dc, const Rect *rect, U color) {
    H brush = CreateSolidBrush(color);
    CHECK(brush && FillRect(dc, rect, brush) && DeleteObject(brush), 10);
}
static void label(H dc, int x, int y, const W *s, U n, U color) {
    CHECK(SetTextColor(dc, color) != 0xffffffffu, 11);
    CHECK(TextOutW(dc, x, y, s, (int)n), 12);
}
#ifdef POINTERS
#include "../buttons/menu.h"
#endif
static void paint(H w) {
    static const Rect background = {0, 0, 160, 96}, bar = {0, 0, 160, 24}, accent = {0, 0, 4, 24};
    static const Rect line = {8, 68, 152, 69};
    H dc = GetDC(w);
    CHECK(dc && SetBkMode(dc, 1), 9);
    fill(dc, &background, 0xf3f6f8);
    fill(dc, &bar, 0x483321);
    fill(dc, &line, 0xd7dcdc);
#if defined(_M_ARM64)
    fill(dc, &accent, 0xc1c337);
    label(dc, 10, 4, L"メモ  ARM64", 9, 0xffffff);
#else
    fill(dc, &accent, 0x3989f4);
    label(dc, 10, 4, L"メモ  x64", 7, 0xffffff);
#endif
    label(dc, 120, 4, state, 2, 0xd9ecd2);
    if (length)
        label(dc, 10, 27, note + (length > 8 ? length - 8 : 0), length > 8 ? 8 : length, 0x483321);
    if (pending)
        label(dc, 10, 47, composition + (pending > 8 ? pending - 8 : 0), pending > 8 ? 8 : pending,
              0x80630b);
    else
        label(dc, 10, 47, L"かな", 2, 0x897866);
#ifdef POINTERS
    toolbar(dc);
#else
    label(dc, 4, 74, L"保存 読込 複写 貼付", 11, 0x665544);
#endif
    CHECK(ReleaseDC(w, dc), 13);
}
static void file_command(int writing) {
    H f =
        CreateFileW(L"手帳.txt", writing ? 0x40000000 : 0x80000000, 3, 0, writing ? 2 : 3, 128, 0);
    if (f == (H)-1) {
        state = L"なし";
        return;
    }
    U n = 0;
    if (writing) {
        CHECK(WriteFile(f, note, length * 2, &n, 0) && n == length * 2, 20);
        state = L"保存";
    } else {
        CHECK(ReadFile(f, note, sizeof note, &n, 0) && !(n & 1) && n <= 2 * Limit, 21);
        length = n / 2;
        note[length] = 0;
        state = L"読込";
    }
    CHECK(CloseHandle(f), 22);
}
static void clipboard_command(H w, int copy) {
    if (!OpenClipboard(w)) {
        state = L"待機";
        return;
    }
    if (copy) {
        H h = GlobalAlloc(0x42, 2 * (length + 1));
        W *data = GlobalLock(h);
        CHECK(data, 23);
        for (unsigned i = 0; i <= length; i++)
            data[i] = note[i];
        GlobalUnlock(h);
        CHECK(EmptyClipboard() && SetClipboardData(13, h), 24);
        state = L"複写";
    } else {
        H h = GetClipboardData(13);
        if (!h)
            state = L"なし";
        else {
            const W *data = GlobalLock(h);
            CHECK(data, 25);
            length = 0;
            while (length < Limit && data[length]) {
                note[length] = data[length];
                length++;
            }
            note[length] = 0;
            GlobalUnlock(h);
            state = L"貼付";
        }
    }
    CHECK(CloseClipboard(), 26);
}
static Word procedure(H w, U m, Word key, Word detail) {
    if (m == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (m == 0x8001) {
        paint(w);
        return 0;
    }
    if (m == 0x10d || m == 0x10e || m == 0x307)
        return 0;
    if (m == 0x10f) {
        pending = 0;
        if (detail & (0x800 | 8)) {
            H im = ImmGetContext(w);
            U field = (detail & 0x800) ? 0x800 : 8;
            int n = ImmGetCompositionStringW(im, field, 0, 0);
            CHECK(n >= 0 && !(n & 1) && n <= (int)sizeof composition, 14);
            CHECK(ImmGetCompositionStringW(im, field, composition, sizeof composition) == n, 15);
            CHECK(ImmReleaseContext(w, im), 16);
            pending = (U)n / 2;
            if (field == 0x800) {
                for (U i = 0; i < pending && length < Limit; i++)
                    note[length++] = composition[i];
                pending = 0;
                note[length] = 0;
            }
        }
        state = pending ? L"変換" : L"入力";
        paint(w);
        return 0;
    }
#ifdef POINTERS
    if ((m >= 0x200 && m <= 0x202) || m == 0x215) {
        U which = button_input(w, m, key, detail);
        if (!which)
            return 0;
        m = 0x100;
        key = 0x70 + which;
    }
#endif
    if (m == 0x100) {
        if (key == 0x71 || key == 0x72)
            file_command(key == 0x71);
        else if (key == 0x73 || key == 0x74)
            clipboard_command(w, key == 0x73);
        else if (key == 0x77) {
            length = 0;
            note[0] = 0;
            state = L"消去";
        } else
            return 0;
        paint(w);
        return 0;
    }
    if (m == 0x102) {
        if (key == 27) {
            CHECK(DestroyWindow(w), 17);
            return 0;
        }
        if (key == 8 && length)
            length--;
        if (key >= 32 && length < Limit)
            note[length++] = (W)key;
        note[length] = 0;
        state = L"入力";
        paint(w);
        return 0;
    }
    return DefWindowProcW(w, m, key, detail);
}
void start(void) {
    wc.proc = procedure;
    wc.name = L"日本語メモ";
    wc.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    H im = ImmGetContext(w);
    CHECK(im && ImmSetOpenStatus(im, 1) && ImmGetOpenStatus(im), 3);
    CHECK(ImmReleaseContext(w, im), 4);
    ShowWindow(w, 5);
    CHECK(PostMessageW(w, 0x8001, 0, 0), 5);
    for (;;) {
        int more = GetMessageW(&message, 0, 0, 0);
        CHECK(more != -1, 6);
        if (!more)
            ExitProcess((U)message.wp);
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}
