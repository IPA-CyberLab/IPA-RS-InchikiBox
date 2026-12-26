// Capture UTF-8 records on any reference locale. All formatted records
// describe fixed dates. The live clock tests never print the host's time.
typedef unsigned short W;
typedef unsigned U;
typedef unsigned long long Q;
typedef struct {
    W year, month, weekday, day, hour, minute, second, ms;
} Time;
typedef void *H;
#define API __declspec(dllimport)
API U GetLastError(void);
API __declspec(noreturn) void ExitProcess(U);
API int WriteFile(H, const void *, U, U *, H);
API H GetStdHandle(U);
API int WideCharToMultiByte(U, U, const W *, int, char *, int, const char *, int *);
API int GetLocaleInfoEx(const W *, U, W *, int);
API int GetDateFormatEx(const W *, U, const Time *, const W *, W *, int, const W *);
API int GetTimeFormatEx(const W *, U, const Time *, const W *, W *, int);
API int SystemTimeToFileTime(const Time *, Q *);
API int FileTimeToSystemTime(const Q *, Time *);
API void GetSystemTime(Time *);
API void GetLocalTime(Time *);
API int FileTimeToLocalFileTime(const Q *, Q *);
API int LocalFileTimeToFileTime(const Q *, Q *);
API int CompareFileTime(const Q *, const Q *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static const W locale[] = L"ja-JP";
static W line[96];
static char utf[256];
static void print(int n) {
    if (!n) {
        U e = GetLastError();
        line[0] = '!';
        for (unsigned i = 0; i < 4; i++) {
            line[4 - i] = '0' + e % 10;
            e /= 10;
        }
        n = 6;
    }
    CHECK(n <= 96, 5);
    line[n - 1] = '\n';
    int len = WideCharToMultiByte(65001, 0, line, n, utf, sizeof utf, 0, 0);
    U done;
    CHECK(len > 0 && WriteFile(GetStdHandle(-11), utf, len, &done, 0) && done == (U)len, 6);
}
static void date(const Time *t, U flags, const W *format) {
    int n = GetDateFormatEx(locale, flags, t, format, 0, 0, 0);
    int m = GetDateFormatEx(locale, flags, t, format, line, 96, 0);
    CHECK(n == m, 7);
    print(m);
}
static void time(const Time *t, U flags, const W *format) {
    int n = GetTimeFormatEx(locale, flags, t, format, 0, 0);
    int m = GetTimeFormatEx(locale, flags, t, format, line, 96);
    CHECK(n == m, 8);
    print(m);
}
static const U fields[] = {0x5c, 0x1f, 0x20, 0x1006, 0x78, 0x1003, 0x79,  0x28,
                           0x29, 0x2a, 0x31, 0x38,   0x44, 0x1004, 0x1009};
static const W changes[][3] = {{1868, 1, 1},   {1912, 7, 29}, {1912, 7, 30}, {1926, 12, 24},
                               {1926, 12, 25}, {1989, 1, 7},  {1989, 1, 8},  {2019, 4, 30},
                               {2019, 5, 1},   {2026, 12, 26}};
void start(void) {
    Q stamp, other;
    Time now;
    GetSystemTime(&now);
    CHECK(SystemTimeToFileTime(&now, &stamp) && FileTimeToLocalFileTime(&stamp, &other), 1);
    CHECK(LocalFileTimeToFileTime(&other, &other) && CompareFileTime(&stamp, &other) == 0, 2);
    GetLocalTime(&now);
    CHECK(SystemTimeToFileTime(&now, &other) && FileTimeToSystemTime(&other, &now), 3);
    Time t = {1601, 1, 6, 1, 0, 0, 0, 0};
    CHECK(SystemTimeToFileTime(&t, &stamp) && !stamp, 9);
    t.year = 1970;
    CHECK(SystemTimeToFileTime(&t, &other) && other == 116444736000000000ull, 10);
    CHECK(CompareFileTime(&stamp, &other) < 0 && CompareFileTime(&other, &stamp) > 0, 11);
    t = (Time){2000, 2, 6, 29, 17, 4, 9, 327};
    CHECK(SystemTimeToFileTime(&t, &stamp), 12);
    stamp += 9999;
    CHECK(FileTimeToSystemTime(&stamp, &now) && now.day == 29 && now.weekday == 2 && now.ms == 327,
          13);
    t.year = 1900;
    CHECK(!SystemTimeToFileTime(&t, &stamp), 14);
    t.year = 2000;
    stamp = 1ull << 63;
    CHECK(!FileTimeToSystemTime(&stamp, &now), 15);
    U page = 0;
    CHECK(GetLocaleInfoEx(locale, 0x20001004, (W *)&page, 2) == 2 && page == 932, 16);
    for (U i = 0; i < sizeof fields / sizeof *fields; i++)
        print(GetLocaleInfoEx(locale, fields[i] | 0x80000000u, line, 96));
    date(&t, 0, 0);
    date(&t, 2, 0);
    date(&t, 8, 0);
    date(&t, 128, 0);
    date(&t, 5, 0);
    date(&t, 6, 0);
    date(&t, 0, L"y yy yyy yyyy M MM MMM MMMM d dd ddd dddd");
    date(&t, 0, L"g gg yyyy'年'M'月'd'日' '('ddd')' ''");
    time(&t, 0, 0);
    time(&t, 1, 0);
    time(&t, 2, 0);
    time(&t, 0, L"t tt h hh H HH m mm s ss");
    t.hour = 0;
    time(&t, 0, L"tt h'時'm'分's'秒'");
    time(&t, 0, 0);
    for (U i = 0; i < sizeof changes / sizeof *changes; i++) {
        t.year = changes[i][0];
        t.month = changes[i][1];
        t.day = changes[i][2];
        date(&t, 6, 0);
    }
    date(&t, 4, L"gg y'年'M'月'd'日'");
    date(&t, 3, 0);
    t.hour = 26;
    date(&t, 0, L"yyyy/MM/dd");
    time(&t, 0, 0);
    t.day = 32;
    t.hour = 8;
    date(&t, 0, 0);
    time(&t, 0, L"HH:mm");
    t.day = 26;
    CHECK(!GetDateFormatEx(locale, 0, &t, 0, line, 2, 0) && GetLastError() == 122, 17);
    CHECK(!GetTimeFormatEx(locale, 0, &t, 0, line, 2) && GetLastError() == 122, 18);
    ExitProcess(0);
}
