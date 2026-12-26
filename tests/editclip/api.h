// Only run on a disposable, isolated Windows desktop. Clear any prior
// data first. Supply all text ourselves and do not inspect host formats.
#include "../editmeta/api.h"
API int OpenClipboard(H);
API int EmptyClipboard(void);
API int CloseClipboard(void);
API int IsClipboardFormatAvailable(U);
enum { Cut = 0x300, Copy, Paste, Clear, Redo };
static inline void empty(H p) {
    CHECK(OpenClipboard(p), 20);
    CHECK(EmptyClipboard(), 21);
    CHECK(CloseClipboard(), 22);
}
static inline H blank(Proc proc) {
    H p = open_view(proc);
    empty(p);
    return p;
}
static inline void finish(H p) {
    empty(p);
    finish_tree(p);
}
static inline void put(H h) {
    choose(h, 0, ~0u);
    msg(h, Copy, 0);
    CHECK(IsClipboardFormatAvailable(13), 23);
}
