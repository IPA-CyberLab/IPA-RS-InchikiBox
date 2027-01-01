#include "../filechange/api.h"
typedef D (*Report)(Q, Q, Q, Q, D, D, Q, Q, void *);
API int GetFileSizeEx(Q, Q *);
API int CopyFileExW(const W *, const W *, Report, void *, D *, D);
API int CopyFileExA(const char *, const char *, Report, void *, D *, D);
