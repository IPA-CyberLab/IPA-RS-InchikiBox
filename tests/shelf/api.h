// Both guests use the Win64 ABI with no SDK, CRT or shared process memory.
#include "../form/api.h"
typedef struct {
    U attributes, times[6], high, size, reserved[2];
    W name[260], alternate[14];
} DirectoryEntry;
typedef struct {
    U attributes, times[6], volume, high, size, links, index_high, index_low;
} FileInfo;
_Static_assert(sizeof(DirectoryEntry) == 592 && sizeof(FileInfo) == 52, "Win64 file records");
API H CreateMutexW(H, int, const W *);
API int ReleaseMutex(H);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API int GetFileInformationByHandle(H, FileInfo *);
API int CreateDirectoryW(const W *, H);
API int MoveFileExW(const W *, const W *, U);
API int FlushFileBuffers(H);
API int DeleteFileW(const W *);
API H FindFirstFileW(const W *, DirectoryEntry *);
API int FindNextFileW(H, DirectoryEntry *);
API int FindClose(H);
API H FindFirstChangeNotificationW(const W *, int, U);
API int FindNextChangeNotification(H);
API int FindCloseChangeNotification(H);
API int InvalidateRect(H, const Rect *, int);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);

#define TITLE L"共有書庫 " HERE
#define LIBRARY L"共有書庫"
#define ARCHIVE LIBRARY L"\\保管"
#define TEMPORARY HERE L"書庫作業中.tmp"
#define BAD ((H)~0ull)
enum {
    MaxTitle = 8,
    MaxLine = 13,
    Capacity = 6,
    Rows = 60,
    Caption,
    Line,
    AddRow = 0x180,
    ResetRows = 0x184,
    SelectRow = 0x186,
    CurrentRow = 0x188,
    RowHeight = 0x1a0,
    Blank = 1,
    ReadRow,
    Keep,
    Rename,
    Duplicate,
    Transfer,
    Switch,
    Reload
};
typedef struct {
    W name[MaxTitle + 1];
} Title;
typedef struct {
    Title title;
    W text[MaxLine + 1];
    U serial, high, low;
} Document;

static H instance, window, rows, caption, line, mutex, changes, closing;
static Document opened;
static Title items[Capacity];
static U count, action;
static int archived, dirty, stale, live, loading, kana, full;
static const W *feedback;
static void close_handle(H h) {
    CHECK(CloseHandle(h), 11);
}
static U length(const W *text) {
    U n = 0;
    while (text[n])
        n++;
    return n;
}
static int compare(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)*a - (int)*b;
}
static W *copy(W *to, const W *from) {
    while (*from)
        *to++ = *from++;
    *to = 0;
    return to;
}
static void enter(void) {
    U state = WaitForSingleObject(mutex, 5000);
    CHECK(state == 0 || state == 128, 12);
}
static void leave(void) {
    CHECK(ReleaseMutex(mutex), 13);
}
