// Two user applications with independent menu bars and documents. No
// shared pointers: successful delivery posts a private window message.
#include "../form/api.h"
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API int InvalidateRect(H, const Rect *, int);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API int FlushFileBuffers(H);
API int MoveFileExW(const W *, const W *, U);
API int GetFileSizeEx(H, Word *);
API H CreateMenu(void);
API H CreatePopupMenu(void);
API int AppendMenuW(H, U, Word, const W *);
API H GetMenu(H);
API H GetSubMenu(H, int);
API int EnableMenuItem(H, U, U);
API U GetMenuState(H, U, U);
API U CheckMenuItem(H, U, U);
API int CheckMenuRadioItem(H, U, U, U, U);
API int SetMenuInfo(H, const void *);
API int SetMenuDefaultItem(H, U, U);
API U GetMenuItemID(H, int);
API int IsMenu(H);
typedef struct {
    U size, mask, style, height;
    H brush;
    U help;
    Word data;
} MenuInfo;
_Static_assert(sizeof(MenuInfo) == 40, "MENUINFO is 40 bytes on Win64");
enum {
    Letters = 25,
    Signature = 0x31445243,
    StoreCard = 101,
    ReadCard,
    EndSession,
    SelectAll = 201,
    CopyLine,
    PasteLine,
    UndoEdit,
    ClearLine,
    Teal = 301,
    Plum,
    Starred,
    DeliverCard = 401,
    TakeCard,
    Input = 501,
    Received = 0x8006
};
typedef struct {
    U magic, palette, star;
    W text[Letters + 1];
} Card;
_Static_assert(sizeof(Card) == 64, "fixed card record");
static const W class_name[] = L"手紙を交換";
static const W *const names[] = {L"交換カード・海", L"交換カード・山"};
static const W *const paths[] = {L"海の手紙.dat", L"山の手紙.dat"};
static const W *const temp[] = {L"海の手紙.tmp", L"山の手紙.tmp"};
static H main_window, edit, bar, file_menu, edit_menu, view_menu, closing;
static U self, live, loading, exists, received, star, palette, inside;
static Card letter;
static const W *status;
static U length(const W *s) {
    U n = 0;
    while (s[n])
        n++;
    return n;
}
static void refresh(void) {
    if (live)
        CHECK(InvalidateRect(main_window, 0, 0), 40);
}
