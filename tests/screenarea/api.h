#include "../threadnames/api.h"
typedef struct {
    W c, a;
} Cell;
typedef struct {
    short l, t, r, b;
} Rect;
typedef struct {
    D size;
    int visible;
} Cursor;
typedef struct {
    W w, h, x, y, a;
    Rect window;
    W maxw, maxh;
} Info;
_Static_assert(sizeof(Cell) == 4 && sizeof(Rect) == 8 && sizeof(Info) == 22, "screen ABI");
API Q CreateConsoleScreenBuffer(D, D, void *, D, void *);
API int GetConsoleScreenBufferInfo(Q, Info *);
API int SetConsoleCursorPosition(Q, D);
API int GetConsoleCursorInfo(Q, Cursor *);
API int SetConsoleCursorInfo(Q, const Cursor *);
API int WriteConsoleOutputW(Q, const Cell *, D, D, Rect *);
API int ReadConsoleOutputW(Q, Cell *, D, D, Rect *);
API int WriteConsoleOutputCharacterW(Q, const W *, D, D, D *);
API int WriteConsoleOutputAttribute(Q, const W *, D, D, D *);
API int FillConsoleOutputCharacterW(Q, W, D, D, D *);
API int FillConsoleOutputAttribute(Q, W, D, D, D *);
API int ReadConsoleOutputCharacterW(Q, W *, D, D, D *);
API int ReadConsoleOutputAttribute(Q, W *, D, D, D *);
static D xy(int x, int y) {
    return (W)x | ((D)(W)y << 16);
}
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
