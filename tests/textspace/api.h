#include "../textorigin/api.h"
typedef struct {
    int left, top, right, bottom;
} Area;
enum { Opaque = 2, Clip = 4, Pair = 0x2000 };
API int ExtTextOutA(H, int, int, U, const Area *, const char *, U, const int *);
API int ExtTextOutW(H, int, int, U, const Area *, const W *, U, const int *);
API int SetBkMode(H, int);
API U SetBkColor(H, U);
API U SetTextColor(H, U);
