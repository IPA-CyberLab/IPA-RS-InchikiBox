#include "../editor/windows.h"
#include "../fontapi/api.h"
API int ImmGetCompositionFontW(H, WideFont *);
API int ImmGetCompositionFontA(H, AnsiFont *);
API int ImmSetCompositionFontW(H, const WideFont *);
API int ImmSetCompositionFontA(H, const AnsiFont *);
API H ImmCreateContext(void);
API int ImmDestroyContext(H);
API H SetFocus(H);
API int PeekMessageW(Message *, H, U, U, U);
