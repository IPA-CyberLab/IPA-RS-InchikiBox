#include "../classes/api.h"
typedef unsigned char B;
typedef struct {
    U code;
    W group, part;
    B tail[8];
} Folder;
_Static_assert(sizeof(Folder) == 16, "Windows GUID");
API H CoTaskMemAlloc(Word);
API H CoTaskMemRealloc(H, Word);
API void CoTaskMemFree(H);
API U SHGetKnownFolderPath(const Folder *, U, H, W **);
API U SHGetFolderPathW(H, int, H, U, W *);
API U SHGetFolderPathA(H, int, H, U, char *);
API int SHGetSpecialFolderPathW(H, W *, int, int);
API int SHGetSpecialFolderPathA(H, char *, int, int);
API int SHCreateDirectoryExW(H, const W *, H);
API int SHCreateDirectoryExA(H, const char *, H);
API U GetEnvironmentVariableW(const W *, W *, U);
API U GetCurrentDirectoryW(U, W *);
API U GetCurrentDirectoryA(U, char *);
API int RemoveDirectoryW(const W *);
API int RemoveDirectoryA(const char *);
API int CreateDirectoryW(const W *, H);
API U GetFileAttributesW(const W *);
API int DeleteFileW(const W *);
API H GetProcAddress(H, const char *);
API int MultiByteToWideChar(U, U, const char *, int, W *, int);
enum { Create = 0x8000, NoVerify = 0x4000, Default = 0x400 };
static const Folder personal = {
    0xfdd39ad0, 0x238f, 0x46af, {0xad, 0xb4, 0x6c, 0x85, 0x48, 0x03, 0x69, 0xc7}};
static const Folder roaming = {
    0x3eb685db, 0x65f9, 0x4cf6, {0xa0, 0x3a, 0xe3, 0xef, 0x65, 0x72, 0x9f, 0x3d}};
static const Folder profile = {
    0x5e6c858f, 0x0e22, 0x4760, {0x9a, 0xfe, 0xea, 0x33, 0x17, 0xb6, 0x71, 0x73}};
static const Folder local = {
    0xf1b32785, 0x6fba, 0x4fcf, {0x9d, 0x55, 0x7b, 0x8e, 0x7f, 0x15, 0x70, 0x91}};
static inline W folded(W a) {
    return a >= 'A' && a <= 'Z' ? a + 32 : a;
}
static inline int same(const W *p, const W *q) {
    for (U i = 0; i < 260; ++i) {
        if (folded(p[i]) != folded(q[i]))
            return 0;
        if (!p[i])
            return 1;
    }
    return 0;
}
static inline U len(const W *p) {
    for (U i = 0; i < 260; ++i)
        if (!p[i])
            return i;
    return 260;
}
