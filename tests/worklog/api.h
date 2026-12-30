#include "../editor/windows.h"
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    unsigned char reserved[32];
} Paint;
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API H SetFocus(H);
API Word SendMessageW(H, U, Word, Word);
API int SetForegroundWindow(H);
API int SetWindowTextW(H, const W *);
API short GetKeyState(int);
#define CHECK(test, n)                                                                             \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(n);                                                                        \
    } while (0)
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API int InvalidateRect(H, const Rect *, int);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API int FlushFileBuffers(H);
API int MoveFileExW(const W *, const W *, U);
API int GetFileSizeEx(H, Word *);
API H GlobalFree(H);
API int NotifyChangeEventLog(H, H);
API H RegisterEventSourceW(const W *, const W *);
API int DeregisterEventSource(H);
API H OpenEventLogW(const W *, const W *);
API int CloseEventLog(H);
API int GetNumberOfEventLogRecords(H, U *);
API int GetOldestEventLogRecord(H, U *);
API int ReportEventW(H, W, W, U, H, W, U, const W **, const void *);
API int ReadEventLogW(H, U, U, void *, U, U *, U *);
typedef struct {
    U length, signature, number, generated, written, id;
    W type, count, category, flags;
    U closing, texts, sidSize, sid, rawSize, raw;
} Record;
_Static_assert(sizeof(Record) == 56 && __builtin_offsetof(Record, texts) == 36, "EVENTLOGRECORD");

// The session log retains 16 records. Only the viewer opens the export file.
enum { Rows = 16, Page = 5, Limit = 21, FirstID = 0x60000100 };
typedef struct {
    U serial, level;
    W text[Limit + 1];
} Note;
typedef struct {
    Note rows[Rows];
    U n;
} Book;
static H window, edit, events, wake[2];
static U viewer, live, level, archive, filter, selection, first, sent;
static const W source[] = L"作業記録";
static const W *const levels[] = {L"情報", L"注意", L"異常", L"すべて"};
static const W *status;
static Book books[3], *current = books, *saved = books + 1, *pending = books + 2;
static void replace(Book **dest) {
    Book *prev = *dest;
    *dest = pending;
    pending = prev;
}
static Note last;
static U order[Rows], visible;
static U length(const W *s) {
    U len = 0;
    while (s[len])
        len++;
    return len;
}
static void redraw(void) {
    if (live)
        CHECK(InvalidateRect(window, 0, 0), 31);
}
static void announce(const W *s) {
    status = s;
    redraw();
}
static U decimal(W *p, U value) {
    U i = 0;
    if (value >= 10)
        i = decimal(p, value / 10);
    p[i++] = '0' + value % 10;
    p[i] = 0;
    return i;
}
static int readable(const W *p, U n) {
    if (!n || n > Limit)
        return 0;
    for (U i = 0; i < n; i++)
        if (p[i] < 32 || (p[i] >= 0x7f && p[i] <= 0x9f) || (p[i] >= 0xd800 && p[i] <= 0xdfff) ||
            p[i] >= 0xfffe)
            return 0;
    return 1;
}
static Note *row(U index) {
    return &(archive ? saved : current)->rows[order[index]];
}
static void choose(U i) {
    selection = i;
    if (first > i)
        first = i;
    if (first + Page <= i)
        first = i - Page + 1;
    redraw();
}
static void list(void) {
    Book *book = archive ? saved : current;
    visible = 0;
    for (U i = book->n; i-- > 0;)
        if (filter == 3 || filter == book->rows[i].level)
            order[visible++] = i;
    choose(0);
}
