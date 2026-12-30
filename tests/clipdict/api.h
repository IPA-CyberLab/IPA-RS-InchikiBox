#include "../ucrtdll/api.h"
API D GetLastError(void);
API void SetLastError(D);
API D RegisterClipboardFormatW(const W *);
API D RegisterClipboardFormatA(const char *);
API int GetClipboardFormatNameW(D, W *, int);
API int GetClipboardFormatNameA(D, char *, int);
enum { AnsiText = 1, OemText = 7, UnicodeText = 13, Locale = 16, Marker = 0x1234 };
