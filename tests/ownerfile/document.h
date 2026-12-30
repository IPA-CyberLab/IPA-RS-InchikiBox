// An ordinary Win64 note window. Each instance owns its controls and
// dialogs. Only the virtual Win32 volume is shared between processes.
#include "../editor/windows.h"
API int UpdateWindow(H);
API H GetFocus(void);
API H SetFocus(H);
API H GetDlgItem(H, int);
API Word SendMessageW(H, U, Word, Word);
API int SetWindowTextW(H, const W *);
API short GetKeyState(int);
#ifdef _M_ARM64
#define ARCH L"ARM64"
#else
#define ARCH L"x64"
#endif
#define CHECK(expr, code)                                                                          \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
API const W *GetCommandLineW(void);
API int GetFileSizeEx(H, Word *);
API int MoveFileExW(const W *, const W *, U);
API int DeleteFileW(const W *);
API int FlushFileBuffers(H);
API int IsWindowEnabled(H);
API int MessageBoxW(H, const W *, const W *, U);
typedef struct {
    U size;
    H owner, instance;
    const W *filter;
    W *custom;
    U max_custom, index;
    W *name;
    U capacity;
    W *leaf;
    U maximum;
    const W *initial, *caption;
    U flags;
    W offset, extension;
    const W *defext;
    Word data;
    H hook, resource, reserved;
    U zero, extra;
} FileArgs;
_Static_assert(sizeof(FileArgs) == 152 && __builtin_offsetof(FileArgs, offset) == 100, "Win64");
API int GetOpenFileNameW(FileArgs *);
API int GetSaveFileNameW(FileArgs *);
API U CommDlgExtendedError(void);
enum { NoteText = 301, Open, Save, Clear, Close, Status, ButtonsY = FieldHeight + 72 };
static H instance, page, field, status;
static int changed, busy, right;
static const W label[] = TITLE L"  /  " ARCH;
static const W path[] = L"C:\\Inchiki\\日記.txt";
static const W *temps[] = {L"C:\\Inchiki\\memo1.tmp", L"C:\\Inchiki\\memo2.tmp"};
static W content[Limit + 2];
static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int read_note(const W *name) {
    H f = CreateFileW(name, 0x80000000, 1, 0, 3, 0x80, 0);
    if (f == (H) ~(Word)0)
        return 0;
    Word bytes;
    U count;
    int ok = GetFileSizeEx(f, &bytes) && !(bytes & 1) && bytes >= 2 && bytes <= 2 * (Limit + 1) &&
             ReadFile(f, content, bytes, &count, 0) && count == bytes && content[0] == 0xfeff;
    if (!CloseHandle(f) || !ok)
        return 0;
    for (U i = 1; i < count / 2; i++)
        if (!content[i] || (!Journal && (content[i] == 10 || content[i] == 13)))
            return 0;
    content[count / 2] = 0;
    return 1;
}
static int write_note(const W *name) {
    const W *temp = temps[right];
    H f = CreateFileW(temp, 0x40000000, 0, 0, 1, 0x80, 0);
    if (f == (H) ~(Word)0)
        return 0;
    content[0] = 0xfeff;
    U bytes = 2 * (1 + GetWindowTextW(field, content + 1, Limit + 1)), written;
    int ok = WriteFile(f, content, bytes, &written, 0) && written == bytes && FlushFileBuffers(f);
    if (CloseHandle(f) && ok && MoveFileExW(temp, name, 1))
        return 1;
    DeleteFileW(temp);
    return 0;
}
static void report(const W *value) {
    CHECK(SetWindowTextW(status, value), 21);
}
static void choose(int save) {
    static W name[152], leaf[64];
    name[0] = leaf[0] = 0;
    if (save) {
        name[0] = L'日';
        name[1] = L'記';
        name[2] = 0;
    }
    FileArgs a = {.size = sizeof a,
                  .owner = page,
                  .filter = L"文書 (*.txt)\0*.txt\0",
                  .index = 1,
                  .name = name,
                  .capacity = 152,
                  .leaf = leaf,
                  .maximum = 64,
                  .defext = L"txt",
                  .flags = 0x9080c | (save ? 2 : 0x1000)};
    int done = save ? GetSaveFileNameW(&a) : GetOpenFileNameW(&a);
    U reason = CommDlgExtendedError();
    CHECK(GetDlgItem(page, NoteText) == field && IsWindowEnabled(page), 22);
    if (!done) {
        CHECK(!reason, 23);
        report(changed ? L"未保存" : L"キャンセル");
        return;
    }
    if (save ? !write_note(name) : !read_note(name)) {
        CHECK(MessageBoxW(page, save ? L"保存できません" : L"読込できません", label, 0x30), 24);
        return;
    }
    if (!save)
        CHECK(SetWindowTextW(field, content + 1), 25);
    changed = 0;
    report(save ? L"保存しました" : L"読み込みました");
    CHECK(SetWindowTextW(page, leaf), 26);
}
static void command(U id) {
    if (busy)
        return;
    busy = 1;
    if (id != Save && changed) {
        int result = MessageBoxW(page, L"変更を破棄しますか？", label, 0x124);
        CHECK(result == 6 || result == 7, 27);
        if (result == 7)
            goto back;
    }
    if (id == Close) {
        CHECK(DestroyWindow(page), 28);
        return;
    }
    if (id == Clear) {
        CHECK(SetWindowTextW(field, L"") && SetWindowTextW(page, label), 29);
        changed = 0;
        report(L"新しい文書");
    } else
        choose(id == Save);
back:
    SetFocus(field);
    CHECK(GetFocus() == field, 30);
    busy = 0;
}
static Word window(H h, U msg, Word wp, Word lp) {
    if (msg == 0x111) {
        if (wp == (0x300u << 16 | NoteText) && field && status && !busy) {
            changed = 1;
            report(L"未保存");
        }
        if (wp >= Open && wp <= Close)
            command(wp);
        return 0;
    }
    if (msg == 16) {
        command(Close);
        return 0;
    }
    if (msg == 2) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static H item(const W *kind, const W *text, U flags, U id, int x, int y, int w, int height) {
    H c = CreateWindowExW(0, kind, text, 0x50000000 | flags, x, y, w, height, page, (H)(Word)id,
                          instance, 0);
    CHECK(c, 3);
    return c;
}
static void desktop(void) {
    instance = GetModuleHandleW(0);
    Class c = {.proc = window, .instance = instance, .name = label, .background = (H)16};
    CHECK(RegisterClassW(&c), 1);
    page = CreateWindowExW(0, label, label, 0x00cf0000, 24 + 504 * right, Top, 472, Height, 0, 0,
                           instance, 0);
    CHECK(page, 2);
    item(L"STATIC", SECTION L"  /  " ARCH, 0, 1, 20, 17, 168, 22);
    status = item(L"STATIC", L"新しい文書", 2, Status, 231, 17, 204, 22);
    field = item(L"EDIT", L"", Journal ? 0x811044 : 0x810080, NoteText, 20, 52, 416, FieldHeight);
    SendMessageW(field, 0xc5, Limit, 0);
    item(L"BUTTON", L"開く", 0x10000, Open, 20, ButtonsY, 96, 34);
    item(L"BUTTON", L"保存", 0x10000, Save, 126, ButtonsY, 96, 34);
    item(L"BUTTON", L"新規", 0x10000, Clear, 232, ButtonsY, 96, 34);
    item(L"BUTTON", L"閉じる", 0x10000, Close, 338, ButtonsY, 98, 34);
    item(L"STATIC", L"Ctrl+O  開く      Ctrl+S  保存      Esc  閉じる", 0, 2, 20, ButtonsY + 55,
         416, 23);
    ShowWindow(page, 1);
    SetFocus(field);
    CHECK(UpdateWindow(page), 4);
}
void start(void) {
    const W *p = GetCommandLineW();
    if (*p == '"') {
        for (++p; *p && *p != '"'; p++) {
        }
        if (*p)
            p++;
    } else {
        while (*p && *p != ' ')
            p++;
    }
    while (*p == ' ')
        p++;
    if (p[0] == 'V' && p[1] == ' ') {
        CHECK(read_note(path) && same(content + 1, p + 2), 5);
        ExitProcess(0);
    }
    right = *p == '2';
    desktop();
    Message m;
    for (;;) {
        int more = GetMessageW(&m, 0, 0, 0);
        CHECK(more >= 0, 6);
        if (!more)
            break;
        if (m.msg == 256 && m.wp == 27)
            command(Close);
        else if (m.msg == 256 && GetKeyState(17) < 0 && (m.wp == 'O' || m.wp == 'S'))
            command(m.wp == 'S' ? Save : Open);
        else {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    ExitProcess(m.wp);
}
