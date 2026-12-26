typedef unsigned short W;
typedef unsigned int U;
typedef unsigned long long Q;
typedef struct {
    W year, month, weekday, day, hour, minute, second, ms;
} Time;
typedef struct {
    int bias;
    W standard[32];
    Time start;
    int standard_bias;
    W daylight[32];
    Time end;
    int daylight_bias;
} Zone;
_Static_assert(sizeof(Zone) == 172, "TIME_ZONE_INFORMATION");
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API int GetLocaleInfoW(U, U, W *, int);
API int GetDateFormatW(U, U, const Time *, const W *, W *, int);
API int GetTimeFormatW(U, U, const Time *, const W *, W *, int);
API int SystemTimeToFileTime(const Time *, Q *);
API int FileTimeToLocalFileTime(const Q *, Q *);
API int LocalFileTimeToFileTime(const Q *, Q *);
API int TzSpecificLocalTimeToSystemTime(const Zone *, const Time *, Time *);
API int SystemTimeToTzSpecificLocalTime(const Zone *, const Time *, Time *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static int equals(const W *a, const W *b) {
    for (U i = 0; i < 48; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static const Zone jst = {-540}, west = {330};
static const Time utc = {2019, 4, 2, 30, 15, 4, 3, 17};
static const Time leap = {2024, 2, 4, 29, 23, 59, 59, 999};
void start(void) {
    W out[48];
    Q a, b, c;
    Time local, round;
    CHECK(SystemTimeToFileTime(&utc, &a), 1);
    CHECK(FileTimeToLocalFileTime(&a, &b) && LocalFileTimeToFileTime(&b, &c) && a == c, 2);
    CHECK(SystemTimeToTzSpecificLocalTime(&jst, &utc, &local), 3);
    CHECK(local.year == 2019 && local.month == 5 && local.day == 1 && local.weekday == 3, 4);
    CHECK(local.hour == 0 && local.minute == 4 && local.second == 3 && local.ms == 17, 5);
    CHECK(GetDateFormatW(0x411, 6, &local, 0, out, 48) && equals(out, L"令和元年5月1日"), 6);
    CHECK(GetTimeFormatW(0x411, 0, &local, L"tt hh:mm:ss", out, 48) &&
              equals(out, L"午前 12:04:03"),
          7);
    CHECK(GetLocaleInfoW(0x411, 0x2c, out, 48) == 4 && equals(out, L"水曜日"), 8);
    CHECK(TzSpecificLocalTimeToSystemTime(&jst, &local, &round) &&
              SystemTimeToFileTime(&round, &b) && a == b,
          9);
    CHECK(SystemTimeToTzSpecificLocalTime(&west, &utc, &local) && local.hour == 9 &&
              local.minute == 34,
          10);
    CHECK(GetDateFormatW(0x411, 6, &local, 0, out, 48) && equals(out, L"平成31年4月30日"), 11);
    CHECK(SystemTimeToTzSpecificLocalTime(&jst, &leap, &local) && local.month == 3 &&
              local.day == 1 && local.hour == 8,
          12);
    CHECK(TzSpecificLocalTimeToSystemTime(&jst, &local, &round) && round.day == 29 &&
              round.ms == 999,
          13);
    CHECK(GetDateFormatW(0x411, 0, &round, L"yyyy/MM/dd ddd", out, 48) &&
              equals(out, L"2024/02/29 木"),
          14);
    ExitProcess(0);
}
