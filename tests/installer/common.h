typedef unsigned U;
typedef unsigned short W;
typedef void *H;
#define ROOT ((H)0xffffffff80000001ull)
#define KEY L"Software\\InchikiBox-Setup-56EF4"
#define APP L"viewer.exe"
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API U RegCreateKeyExW(H, const W *, U, W *, U, U, H, H *, U *);
API U RegOpenKeyExW(H, const W *, U, U, H *);
API U RegSetValueExW(H, const W *, U, U, const void *, U);
API U RegQueryValueExW(H, const W *, U *, U *, void *, U *);
API U RegDeleteKeyW(H, const W *);
API U RegCloseKey(H);
API U RegFlushKey(H);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static const W caption[] = L"日本語の試験帳";
static int check_title(H key) {
    W text[32];
    U size = sizeof text, type;
    if (RegQueryValueExW(key, L"題名", 0, &type, text, &size) || type != 1 ||
        size != sizeof caption)
        return 0;
    for (U i = 0; i < sizeof caption / 2; i++)
        if (text[i] != caption[i])
            return 0;
    return 1;
}
