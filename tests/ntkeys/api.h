// x64 and ARM64 user-mode ABI. Only a disposable HKCU key is used.
// Fail if the key already exists, before any value is set or deleted.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned char B;
typedef void *H;
typedef struct {
    W len, max;
    const W *data;
} Text;
typedef struct {
    U bytes;
    H root;
    Text *name;
    U flags;
    H sd, sqos;
} Attr;
_Static_assert(sizeof(Attr) == 48 && sizeof(Text) == 16, "64-bit NT ABI");
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API void SetLastError(U);
API U RegCreateKeyExW(H, const W *, U, W *, U, U, H, H *, U *);
API U RegOpenKeyExW(H, const W *, U, U, H *);
API U RegCloseKey(H);
API U RegDeleteKeyW(H, const W *);
API U RegDeleteValueW(H, const W *);
API U RegSetValueExW(H, const W *, U, U, const void *, U);
API U RegQueryValueExW(H, const W *, U *, U *, void *, U *);
API U RegEnumValueW(H, U, W *, U *, U *, U *, void *, U *);
API U RegEnumKeyExW(H, U, W *, U *, U *, W *, U *, H);
API U RegEnumKeyW(H, U, W *, U);
API U RegQueryInfoKeyW(H, W *, U *, U *, U *, U *, U *, U *, U *, U *, U *, H);
API U NtQueryKey(H, U, void *, U, U *);
API U NtEnumerateKey(H, U, U, void *, U, U *);
API U NtCreateKey(H *, U, Attr *, U, Text *, U, U *);
API U NtOpenKey(H *, U, Attr *);
API U NtOpenKeyEx(H *, U, Attr *, U);
API U NtDeleteKey(H);
API U NtFlushKey(H);
API U NtSetValueKey(H, Text *, U, U, const void *, U);
API U NtQueryValueKey(H, Text *, U, void *, U, U *);
API U NtEnumerateValueKey(H, U, U, void *, U, U *);
API U NtDeleteValueKey(H, Text *);
API U NtClose(H);
#define ROOT ((H)0xffffffff80000001ull)
#define ALL 0xf003fu
static const W path[] = L"Software\\InchikiBox-NtKey-7E16";
#ifndef KEY_SELF
static H root;
static U output[96], used;
static void note(U n) {
    if (used >= 95)
        ExitProcess(96);
    output[used++] = n;
}
static void begin(void) {
    U disposition;
    if (RegCreateKeyExW(ROOT, path, 0, 0, 0, ALL, 0, &root, &disposition) || disposition != 1)
        ExitProcess(90);
}
static __declspec(noreturn) void finish(void) {
    if (RegCloseKey(root) || RegDeleteKeyW(ROOT, path))
        ExitProcess(91);
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 97);
}
#endif
