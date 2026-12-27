typedef void *H;
typedef unsigned U;
typedef unsigned short W;
typedef unsigned char B;
#define API __declspec(dllimport)
API H CreateFileW(const W *, U, U, H, U, U, H);
API int ReadFile(H, H, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API int FlushFileBuffers(H);
API int DeleteFileW(const W *);
API int CloseHandle(H);
API U GetLastError(void);
API W *GetCommandLineW(void);
API __declspec(noreturn) void ExitProcess(U);

static U install(const W *name, const B *contents, U bytes) {
    H f = CreateFileW(name, 0x40000000, 0, 0, 1, 128, 0);
    if (f == (H)-1)
        return GetLastError() == 80 ? 80 : 1;
    U n;
    int success = WriteFile(f, contents, bytes, &n, 0) && n == bytes && FlushFileBuffers(f);
    if (!CloseHandle(f))
        return 2;
    if (!success)
        return DeleteFileW(name) ? 3 : 4;
    return 0;
}
static B buffer[16384];
static int verify(const W *name, const B *contents, U bytes) {
    H f = CreateFileW(name, 0x80000000, 0, 0, 3, 128, 0);
    if (f == (H)-1)
        return 0;
    U n;
    int success = ReadFile(f, buffer, bytes + 1, &n, 0) && n == bytes;
    if (!CloseHandle(f) || !success)
        return 0;
    for (U i = 0; i < bytes; i++)
        if (buffer[i] != contents[i])
            return 0;
    return 1;
}
