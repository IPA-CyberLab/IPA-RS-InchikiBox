// The two builds are different peers of the same local Windows program.
// Every operation uses the public Windows ABI. No library startup code.
#include "../form/api.h"
typedef struct {
    Word status, bytes;
    U offset, high;
    H event;
} Pending;
_Static_assert(sizeof(Pending) == 32 && sizeof(Message) == 48, "Win64 LLP64");
API H CreateNamedPipeW(const W *, U, U, U, U, U, U, H);
API int ConnectNamedPipe(H, Pending *);
API int CancelIoEx(H, Pending *);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API int GetOverlappedResult(H, Pending *, U *, int);
API int GetFileSizeEx(H, Word *);
API int FlushFileBuffers(H);
API int MoveFileExW(const W *, const W *, U);
API int InvalidateRect(H, const Rect *, int);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);

#define BOARD L"回覧板 " HERE
#define CARD HERE L"回覧.bin"
#define TEMP_CARD HERE L"回覧.tmp"
#define BAD ((H)~0ull)
enum { Units = 20, Signature = 0x31425249, Notice = 1, Seen = 2, Body = 60 };
typedef struct {
    U signature, issued, received, confirmed, read;
    W draft[Units + 1], sent[Units + 1], item[Units + 1], spare;
} Record;
typedef struct {
    U signature, code, serial;
    W text[Units + 1], spare;
} Letter;
_Static_assert(sizeof(Record) == 148 && sizeof(Letter) == 56, "file and pipe layout");
static Record record;
static Letter incoming, outgoing;
static H instance, window, edit, channel;
static Pending inbox, outbox;
static int live, writing, offline, restored;
static const W *feedback;
static void close_handle(H h) {
    CHECK(CloseHandle(h), 11);
}
static void copy_text(W *to, const W *from) {
    U i = 0;
    for (; i < Units && from[i]; i++)
        to[i] = from[i];
    for (; i <= Units; i++)
        to[i] = 0;
}
// Only single-line BMP text in the application protocol. Never render an
// unterminated packet, a surrogate half or trailing bytes after the NUL.
static int valid_text(const W *text) {
    int end = 0;
    for (U i = 0; i <= Units; i++) {
        U ch = text[i];
        if (!ch)
            end = 1;
        else if (end || ch < 32 || (ch >= 0xd800 && ch < 0xe000))
            return 0;
    }
    return end;
}
