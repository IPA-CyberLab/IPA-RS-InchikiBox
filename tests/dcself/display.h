#include "../pathslots/output.h"
API Q GetDC(Q);
API Q GetDesktopWindow(void);
API int ReleaseDC(Q, Q);
API Q CreateDCA(const char *, const char *, const char *, const void *);
API Q CreateDCW(const W *, const W *, const W *, const void *);
API Q CreateICA(const char *, const char *, const char *, const void *);
API Q CreateICW(const W *, const W *, const W *, const void *);
API int DeleteDC(Q);
API int GetDeviceCaps(Q, int);
API Q CreateCompatibleDC(Q);
API Q CreateCompatibleBitmap(Q, int, int);
API int DeleteObject(Q);
