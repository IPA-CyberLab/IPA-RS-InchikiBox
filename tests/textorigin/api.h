#include "../fontapi/api.h"
API int SaveDC(H);
API int RestoreDC(H, int);
API int MoveToEx(H, int, int, Point *);
API int GetCurrentPositionEx(H, Point *);
API U SetTextAlign(H, U);
API U GetTextAlign(H);
API int TextOutA(H, int, int, const char *, int);
API int TextOutW(H, int, int, const W *, int);
enum { Update = 1, Right = 2, Center = 6, Bottom = 8, Baseline = 24 };
