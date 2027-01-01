#include "../fontfit/api.h"
typedef struct {
    U before, black, after;
} Width;
_Static_assert(sizeof(Width) == 12, "Win32 ABC and ABCFLOAT stride");
API int GetCharABCWidthsA(H, U, U, Width *);
API int GetCharABCWidthsW(H, U, U, Width *);
API int GetCharABCWidthsFloatA(H, U, U, Width *);
API int GetCharABCWidthsFloatW(H, U, U, Width *);
