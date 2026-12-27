#include "../classes/api.h"
// Both Windows LLP64 targets have these field widths and offsets.
typedef struct {
    U size;
    H reserved, desktop, title;
    U x, y, width, height, columns, rows, fill, flags;
    W show, count;
    H blob, stream[3];
} Startup;
_Static_assert(sizeof(Startup) == 104 && __builtin_offsetof(Startup, flags) == 60 &&
                   __builtin_offsetof(Startup, stream) == 80,
               "STARTUPINFO layout");
API void GetStartupInfoW(Startup *);
API void GetStartupInfoA(Startup *);
API int SetStdHandle(U, H);
static inline void snapshot(Startup *s, int wide) {
    SetLastError(MARK);
    if (wide)
        GetStartupInfoW(s);
    else
        GetStartupInfoA(s);
    note(GetLastError());
    note(s->size);
    note(!s->reserved && !s->count && !s->blob);
    note(s->desktop != 0);
    note(s->title != 0);
}
