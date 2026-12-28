// The two programs share the ordinary document format, not pointers. The
// parent rereads the committed file before acknowledging WM_COPYDATA.
#include "../assocwide/docs.h"
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    unsigned char reserved[32];
} Paint;
typedef struct {
    Word channel;
    U bytes;
    const W *text;
} Envelope;
_Static_assert(sizeof(Paint) == 72 && sizeof(Envelope) == 24, "Windows 64-bit UI");
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int InvalidateRect(H, const Rect *, int);
API int UpdateWindow(H);
API H SetFocus(H);
API H GetFocus(void);
API int SetForegroundWindow(H);
API short GetKeyState(int);
API H SetCapture(H);
API H GetCapture(void);
API int ReleaseCapture(void);

#define HOME L"連絡メモ一覧"
#define PAD L"連絡メモ帳"
#define OURS (WRITER ? PAD : HOME)
#define PEER (WRITER ? HOME : PAD)
#define MEMO FOLDER L"\\会議メモ.ibd"
enum { Opened = 0x4120, Changed = 0x4121, Limit = 21, Field = 317, Width = 448, Height = 324 };
static H window, process;
#if WRITER
static H field;
#endif
static W text[64];
static U chars;
static int ready, pressed, saved;
#if !WRITER
static int started;
#endif
static const W *tip;
#include "paint.h"

static int valid_note(const W *p, U n) {
    if (!n || n > Limit)
        return 0;
    for (U i = 0; i < n; i++)
        if (p[i] < 32 || (p[i] >= 0xd800 && p[i] <= 0xdfff))
            return 0;
    return 1;
}
static void refresh(void) {
    CHECK(InvalidateRect(window, 0, 0) && UpdateWindow(window), 10);
}
#if WRITER
static void send_note(U event) {
    H peer = FindWindowW(HOME, 0);
    Envelope message = {event, chars * 2, text};
    CHECK(peer && SendMessageW(peer, 0x4a, (Word)window, (Word)&message) == chars, 11);
}
static void action(void) {
    chars = GetWindowTextW(field, text, COUNT(text));
    if (!valid_note(text, chars)) {
        tip = L"本文を入力してください";
        refresh();
        SetFocus(field);
        return;
    }
    write_doc(MEMO, text, 2 * chars);
    send_note(Changed);
    saved = 1;
    tip = L"保存しました";
    refresh();
    SetFocus(field);
}
static void prepare(void) {
    int count;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 2 && equal(argv[0], REGISTERED) && equal(argv[1], MEMO), 12);
    chars = read_doc(argv[1], text);
    CHECK(!LocalFree(argv) && valid_note(text, chars), 13);
    tip = L"編集できます";
}
#else
static Word receive(H sender, const Envelope *message) {
    if (!process || !sender || sender != FindWindowW(PAD, 0) || !message ||
        (message->channel != Opened && message->channel != Changed) || !message->text ||
        message->bytes & 1 || !valid_note(message->text, message->bytes / 2))
        return 0;
    W current[64];
    U n = read_doc(MEMO, current);
    if (n * 2 != message->bytes)
        return 0;
    for (U i = 0; i < n; ++i)
        if (current[i] != message->text[i])
            return 0;
    for (U i = 0; i <= n; ++i)
        text[i] = current[i];
    chars = n;
    started = 1;
    saved = message->channel == Changed;
    tip = saved ? L"更新を確認しました" : L"メモ帳で開いています";
    refresh();
    return n;
}
static void action(void) {
    if (process) {
        H editor = FindWindowW(PAD, 0);
        if (editor)
            SetForegroundWindow(editor);
        return;
    }
    static ExecuteInfo s;
    s.size = sizeof s;
    s.mask = 0x540;
    s.verb = L"open";
    s.file = MEMO;
    s.directory = FOLDER;
    s.show = 5;
    CHECK(ShellExecuteExW(&s) && s.process, 14);
    process = s.process;
}
static void prepare(void) {
    U attributes = GetFileAttributesW(MEMO);
    if (attributes == ~0u) {
        U reason = GetLastError();
        CHECK(reason == 3 || reason == 2, 15);
        if (reason == 3)
            CHECK(CreateDirectoryW(FOLDER, 0), 16);
        write_doc(MEMO, BEFORE, sizeof BEFORE - 2);
        install();
        tip = L"新しいメモ";
    } else {
        tip = L"前回の保存内容";
        saved = 1;
    }
    static W handler[260];
    CHECK((Word)FindExecutableW(MEMO, 0, handler) > 32 && equal(handler, REGISTERED), 17);
    chars = read_doc(MEMO, text);
    CHECK(valid_note(text, chars), 18);
}
#endif

static void leave(void) {
    H other = FindWindowW(PEER, 0);
    if (other)
        CHECK(PostMessageW(other, 16, 0, 0), 19);
    CHECK(DestroyWindow(window), 20);
}
static int on_button(Word l) {
    int x = (short)l, y = (short)(l >> 16);
    return x >= 282 && x < 422 && y >= 248 && y < 290;
}
static Word procedure(H h, U msg, Word w, Word l) {
    if (msg == 20)
        return 1;
    if (msg == 15) {
        paint(h);
        return 0;
    }
    if (msg == 2) {
        ready = 0;
        PostQuitMessage(0);
        return 0;
    }
    if (msg == 16) {
        CHECK(DestroyWindow(h), 21);
        return 0;
    }
    if (ready) {
#if WRITER
        if (msg == 0x111 && (H)l == field && w >> 16 == 0x300) {
            saved = 0;
            tip = L"編集中";
            refresh();
            return 0;
        }
#else
        if (msg == 0x4a)
            return receive((H)w, (const Envelope *)l);
#endif
        if (msg == 0x201 && on_button(l)) {
            SetCapture(h);
            pressed = 1;
            refresh();
            return 0;
        }
        if (msg == 0x202 && pressed) {
            pressed = 0;
            if (GetCapture() == h)
                CHECK(ReleaseCapture(), 22);
            refresh();
            if (on_button(l))
                action();
            return 0;
        }
        if (pressed && (msg == 0x215 || msg == 0x1f)) {
            pressed = 0;
            refresh();
            return 0;
        }
    }
    return DefWindowProcW(h, msg, w, l);
}

void start(void) {
    prepare();
    setup(OURS, procedure, 0, 0);
    window = CreateWindowExW(0, OURS, OURS, 0x80000000u, WRITER ? 538 : 38, 30, Width, Height, 0, 0,
                             owner(), 0);
    CHECK(window, 23);
#if WRITER
    field = CreateWindowExW(0, L"EDIT", text, 0x50010180u, 38, 137, 372, 32, window, (H)Field,
                            owner(), 0);
    CHECK(field, 24);
    SendMessageW(field, 0xd3, 3, 0x80008);
    SendMessageW(field, 0xc5, Limit, 0);
    SendMessageW(field, 0xb1, chars, chars);
#endif
    ShowWindow(window, 5);
    CHECK(UpdateWindow(window), 25);
    CHECK(SetForegroundWindow(window), 26);
    ready = 1;
#if WRITER
    SetFocus(field);
    CHECK(GetFocus() == field, 27);
    send_note(Opened);
#endif
    Message m;
    int r;
    while ((r = GetMessageW(&m, 0, 0, 0)) > 0) {
        if ((m.msg == 0x100 || m.msg == 0x102) && m.wp == 27) {
            leave();
            continue;
        }
        if (m.msg == 0x100 &&
            (m.wp == 13 || (m.wp == (WRITER ? 'S' : 'O') && GetKeyState(17) < 0))) {
            action();
            continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    CHECK(!r && UnregisterClassW(OURS, owner()), 28);
    if (process)
        CHECK(CloseHandle(process), 29);
    ExitProcess(0);
}
