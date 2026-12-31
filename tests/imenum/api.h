#include "../caret/api.h"
typedef int (*EnumProc)(H, Word);
API int ImmEnumInputContext(U, EnumProc, Word);
API H ImmCreateContext(void);
API int ImmDestroyContext(H);
API U GetLastError(void);
#define TAG 0x61bc237fdead55aaull
