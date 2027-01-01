#include "../fontapi/api.h"
API int GetTextExtentPointA(H, const char *, int, Point *);
API int GetTextExtentPointW(H, const W *, int, Point *);
API int GetTextExtentExPointA(H, const char *, int, int, int *, int *, Point *);
API int GetTextExtentExPointW(H, const W *, int, int, int *, int *, Point *);
API int GetCharWidthA(H, U, U, int *);
API int GetCharWidthW(H, U, U, int *);
API int GetCharWidth32A(H, U, U, int *);
API int GetCharWidth32W(H, U, U, int *);
API int GetCharWidthFloatA(H, U, U, void *);
API int GetCharWidthFloatW(H, U, U, void *);
API int GetTextCharset(H);
API int GetTextCharsetInfo(H, U *, U);
API U GetLastError(void);
