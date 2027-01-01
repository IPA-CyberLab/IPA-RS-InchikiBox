typedef unsigned D;
typedef unsigned short W;
typedef unsigned long long Q;
#define API __declspec(dllimport)
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API int WriteFile(Q, const void *, D, D *, Q);
API int ReadFile(Q, void *, D, D *, Q);
API Q CreateFileW(const W *, D, D, Q, D, D, Q);
API int CloseHandle(Q);
API int DeleteFileW(const W *);
API D GetLastError(void);
API int GetFileInformationByHandle(Q, D *);
API int SetFileTime(Q, const Q *, const Q *, const Q *);
API int ReplaceFileW(const W *, const W *, const W *, D, Q, Q);
API int ReplaceFileA(const char *, const char *, const char *, D, Q, Q);
