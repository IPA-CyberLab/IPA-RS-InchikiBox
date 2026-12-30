// Every conversion runs on a separate array with a nonzero guard after
// the terminator. No native-library formatting is used to derive results.
#include "../ucrtdll/api.h"
API char *_itoa(int, char *, int);
API char *_ltoa(long, char *, int);
API char *_ultoa(D, char *, int);
API char *_i64toa(long long, char *, int);
API char *_ui64toa(Q, char *, int);
API W *_itow(int, W *, int);
API W *_ltow(long, W *, int);
API W *_ultow(D, W *, int);
API W *_i64tow(long long, W *, int);
API W *_ui64tow(Q, W *, int);
#ifndef OLD_NAMES
API int _itoa_s(int, char *, Q, int);
API int _ltoa_s(long, char *, Q, int);
API int _ultoa_s(D, char *, Q, int);
API int _i64toa_s(long long, char *, Q, int);
API int _ui64toa_s(Q, char *, Q, int);
API int _itow_s(int, W *, Q, int);
API int _ltow_s(long, W *, Q, int);
API int _ultow_s(D, W *, Q, int);
API int _i64tow_s(long long, W *, Q, int);
API int _ui64tow_s(Q, W *, Q, int);
#endif
#define ONE(type, fun, arg, radix, text, ok)                                                       \
    do {                                                                                           \
        type buf[67];                                                                              \
        for (D n = 0; n < COUNT(buf); n++)                                                         \
            buf[n] = 42;                                                                           \
        const type *want = text;                                                                   \
        note(ok(fun, arg, buf, radix));                                                            \
        D i = 0;                                                                                   \
        while (i < 66 && want[i] && want[i] == buf[i])                                             \
            i++;                                                                                   \
        note(i);                                                                                   \
        note(want[i] == 0 && buf[i] == 0);                                                         \
        note(buf[i + 1]);                                                                          \
    } while (0)
#define RAW(f, x, b, r) (f(x, b, r) == b)
#define SAFE(f, x, b, r) f(x, b, COUNT(b), r)
void start(void) {
    ONE(char, _itoa, -17, 10, "-17", RAW);
    ONE(char, _ltoa, -1, 16, "ffffffff", RAW);
    ONE(char, _ultoa, ~0u, 10, "4294967295", RAW);
    ONE(char, _i64toa, (-9223372036854775807LL - 1), 10, "-9223372036854775808", RAW);
    ONE(char, _ui64toa, ~0ull, 36, "3w5e11264sgsf", RAW);
    ONE(W, _itow, -2147483647 - 1, 10, L"-2147483648", RAW);
    ONE(W, _ltow, -2, 8, L"37777777776", RAW);
    ONE(W, _ultow, 0, 2, L"0", RAW);
    ONE(W, _i64tow, -1024, 16, L"fffffffffffffc00", RAW);
    ONE(W, _ui64tow, ~0ull, 10, L"18446744073709551615", RAW);
#ifndef OLD_NAMES
    ONE(char, _itoa_s, -17, 10, "-17", SAFE);
    ONE(char, _ltoa_s, -2, 16, "fffffffe", SAFE);
    ONE(char, _ultoa_s, 35, 36, "z", SAFE);
    ONE(char, _i64toa_s, -1, 2, "1111111111111111111111111111111111111111111111111111111111111111",
        SAFE);
    ONE(char, _ui64toa_s, ~0ull, 10, "18446744073709551615", SAFE);
    ONE(W, _itow_s, 61, 16, L"3d", SAFE);
    ONE(W, _ltow_s, -99, 10, L"-99", SAFE);
    ONE(W, _ultow_s, 0, 2, L"0", SAFE);
    ONE(W, _i64tow_s, -17, 16, L"ffffffffffffffef", SAFE);
    ONE(W, _ui64tow_s, ~0ull, 8, L"1777777777777777777777", SAFE);
#endif
    finish();
}
