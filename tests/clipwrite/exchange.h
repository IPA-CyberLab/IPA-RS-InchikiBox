// Disposable desktop only. The two processes transfer their own data both ways.
// No HWND, HGLOBAL or numeric clipboard format id is shared with the peer.
#include "../clip/api.h"
typedef unsigned char B;
API D RegisterClipboardFormatW(const W *);
API int GetClipboardFormatNameW(D, W *, int);
API int GetPriorityClipboardFormat(const D *, int);
API Handle GetClipboardOwner(void);
API Handle GetOpenClipboardWindow(void);
API Word GlobalSize(Handle);
static const W name[] = L"InchikiBox.原稿";
static const W wide[] = L"日本語とｶﾅ\r\n";
static const B cp932[] = {0x93, 0xfa, 0x96, 0x7b, 0x8c, 0xea, 0x82, 0xc6, 0xb6, 0xc5, 13, 10, 0};
static const B original[257] = {0x80, 0, 0xfe, 0, 1, 0, 3, 0xff, [256] = 0x9a};
static const B reply[] = {0xff, 0, 0x80, 0x81, 0};
static void publish(D format, const void *bytes, unsigned size) {
    Handle block = GlobalAlloc(0x42, size);
    B *out = GlobalLock(block);
    CHECK(out, 3);
    for (unsigned i = 0; i < size; i++)
        out[i] = ((const B *)bytes)[i];
    GlobalUnlock(block);
    CHECK(SetClipboardData(format, block) == block && GetClipboardData(format) == block, 4);
}
static void verify(D format, const void *bytes, unsigned size) {
    Handle block = GetClipboardData(format);
    Handle next = GetClipboardData(format);
    int generated = format == 1 || format == 7;
    CHECK(block && next && (block != next) == generated && GlobalSize(block) >= size, 5);
    const B *in = GlobalLock(block);
    CHECK(in, 6);
    for (unsigned i = 0; i < size; i++)
        CHECK(in[i] == ((const B *)bytes)[i], 7);
    GlobalUnlock(block);
}
#ifdef SOURCE_WINDOW
typedef struct {
    Handle hwnd;
    D message;
    Word wp, lp;
    D time, x, y, pad;
} Message;
API int GetMessageW(Message *, Handle, D, D);
API Word DispatchMessageW(Message *);
API void PostQuitMessage(int);
static volatile int destroyed;
#endif
static Word procedure(Handle w, D m, Word wp, Word lp) {
#ifdef SOURCE_WINDOW
    if (m == 0x307) { // WM_DESTROYCLIPBOARD
        destroyed++;
        PostQuitMessage(71);
        return 0;
    }
#endif
    return DefWindowProcW(w, m, wp, lp);
}
void start(void) {
    Class wc = {0};
    wc.name = L"原稿窓";
    wc.proc = procedure;
    wc.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&wc), 1);
    Handle w =
        CreateWindowExW(0, wc.name, L"原稿", 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    Handle sent = CreateEventW(0, 1, 0, L"原稿送信");
    Handle changed = CreateEventW(0, 1, 0, L"校正");
    Handle received = CreateEventW(0, 1, 0, L"受領");
    CHECK(sent && changed && received, 8);
#ifdef SOURCE_WINDOW
    D id = RegisterClipboardFormatW(name);
    CHECK(id >= 0xc000 && OpenClipboard(w) && EmptyClipboard(), 9);
    CHECK(GetOpenClipboardWindow() == w && GetClipboardOwner() == w, 10);
    publish(id, original, sizeof original);
    publish(13, wide, sizeof wide);
    CHECK(CloseClipboard() && SetEvent(sent), 11);
    Message msg;
    for (;;) {
        int more = GetMessageW(&msg, 0, 0, 0);
        CHECK(more != -1, 12);
        if (!more)
            break;
        DispatchMessageW(&msg);
    }
    CHECK(destroyed == 1 && msg.wp == 71 && !WaitForSingleObject(changed, 4000), 13);
    CHECK(OpenClipboard(w) && GetClipboardOwner() && GetClipboardOwner() != w, 14);
    CHECK(!IsClipboardFormatAvailable(13) && !IsClipboardFormatAvailable(1), 15);
    verify(id, reply, sizeof reply);
    CHECK(CloseClipboard() && SetEvent(received), 16);
#else
    CHECK(!WaitForSingleObject(sent, 4000), 17);
    D id = RegisterClipboardFormatW(L"inchikibox.原稿");
    W actual[32];
    CHECK(id >= 0xc000 && GetClipboardFormatNameW(id, actual, 32) == sizeof name / 2 - 1, 18);
    for (unsigned i = 0; i < sizeof name / 2; i++)
        CHECK(name[i] == actual[i], 19);
    CHECK(OpenClipboard(w) && GetOpenClipboardWindow() == w, 20);
    CHECK(GetClipboardOwner() && GetClipboardOwner() != w, 21);
    D priority[] = {2, id, 13};
    CHECK((D)GetPriorityClipboardFormat(priority, 3) == id, 22);
    verify(id, original, sizeof original);
    verify(13, wide, sizeof wide);
    verify(1, cp932, sizeof cp932);
    verify(7, cp932, sizeof cp932);
    D locale = 0x411;
    verify(16, &locale, sizeof locale);
    CHECK(EmptyClipboard() && GetClipboardOwner() == w && !IsClipboardFormatAvailable(id), 23);
    publish(id, reply, sizeof reply);
    CHECK(CloseClipboard() && SetEvent(changed), 24);
    CHECK(!WaitForSingleObject(received, 4000), 25);
#endif
    CHECK(CloseHandle(sent) && CloseHandle(changed) && CloseHandle(received), 26);
    CHECK(DestroyWindow(w), 27);
    ExitProcess(0);
}
