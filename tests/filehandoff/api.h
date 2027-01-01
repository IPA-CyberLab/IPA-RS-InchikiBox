#include "../copyflow/api.h"
typedef struct {
    D size, attributes, flags, qos;
    const void *security;
    Q template;
} Create;
_Static_assert(sizeof(Create) == 32, "Windows 64-bit ABI");
API Q CreateFile2(const W *, D, D, D, const Create *);
API int GetHandleInformation(Q, D *);
API D GetFileAttributesW(const W *);
API int SetFileAttributesW(const W *, D);
API int MoveFileWithProgressW(const W *, const W *, Report, void *, D);
API int MoveFileWithProgressA(const char *, const char *, Report, void *, D);
API int MoveFileExW(const W *, const W *, D);
API int CreateDirectoryW(const W *, const void *);
API int RemoveDirectoryW(const W *);
#define BAD (~0ull)
