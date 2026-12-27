// One executable per ISA. Its final command-line field chooses a lane.
// The work list is exchanged exclusively through the private HKCU hive.
#include "../form/api.h"
API H CreateMutexW(H, int, const W *);
API int ReleaseMutex(H);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API const W *GetCommandLineW(void);
API int InvalidateRect(H, const Rect *, int);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API U RegCreateKeyExW(H, const W *, U, W *, U, U, H, H *, U *);
API U RegNotifyChangeKeyValue(H, int, U, H, int);
API U RegGetValueW(H, const W *, const W *, U, U *, void *, U *);
API U RegSetValueExW(H, const W *, U, U, const void *, U);
API U RegFlushKey(H);
API U RegCloseKey(H);

enum { Columns = 4, Slots = 4, Letters = 8, Entry = 350, BoardSignature = 0x31424b49 };
enum { Add = 1, Advance, Back, Prioritize, Remove };
typedef struct {
    U id, priority;
    W text[Letters + 2];
} Card;
typedef struct {
    U count;
    Card cards[Slots];
} Column;
typedef struct {
    U format, next;
    Column column[Columns];
} Board;
_Static_assert(sizeof(Card) == 28 && sizeof(Board) == 472, "Win64 registry schema");
static Board board;
static U lane, chosen, confirmation, action;
static int live, kana;
static H window, entry, key, gate, changes, closing;
static const W *tip;
static const W *const titles[Columns] = {L"受付", L"準備", L"確認", L"完了"};
static unsigned length(const W *s) {
    unsigned n = 0;
    while (s[n])
        n++;
    return n;
}
static int valid_label(const W *text) {
    if (!text[0])
        return 0;
    for (unsigned j = 0; j <= Letters; j++) {
        U c = text[j];
        if (!c)
            return 1;
        if (c < 32 || (c >= 0xd800 && c <= 0xdfff))
            return 0;
    }
    return 0;
}
