typedef unsigned char B;
typedef unsigned short W;
typedef unsigned long D;
typedef unsigned long long Q;
_Static_assert(sizeof(D) == 4 && sizeof(void *) == 8, "Win64 MSI ABI");
#define API __declspec(dllimport)
#define NONE ((int)0x80000000u)
#define CHECK(condition, n)                                                                        \
    do {                                                                                           \
        if (!(condition))                                                                          \
            ExitProcess(n);                                                                        \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API W *GetCommandLineW(void);
API D MsiCreateRecord(D);
API D MsiRecordGetFieldCount(D);
API int MsiRecordIsNull(D, D);
API D MsiRecordDataSize(D, D);
API D MsiRecordSetInteger(D, D, int);
API int MsiRecordGetInteger(D, D);
API D MsiRecordSetStringW(D, D, const W *);
API D MsiRecordGetStringW(D, D, W *, D *);
API D MsiRecordSetStringA(D, D, const char *);
API D MsiRecordGetStringA(D, D, char *, D *);
API D MsiFormatRecordW(D, D, W *, D *);
API D MsiFormatRecordA(D, D, char *, D *);
API D MsiCloseHandle(D);
API D MsiCloseAllHandles(void);
static int same(const W *a, const W *b) {
    for (D i = 0; i < 1024; i++) {
        if (a[i] != b[i])
            return 0;
        if (!b[i])
            return 1;
    }
    return 0;
}
static int private_profile(void) {
    const W *cmd = GetCommandLineW();
    unsigned end = 0;
    while (cmd[end])
        ++end;
    return end >= 8 && same(cmd + end - 8, L" private");
}
