// Vary the prefix, input width and signed range independently. The end
// pointer is recorded as an offset even for failed conversions.
#include "../ucrtdll/api.h"
API int *_errno(void);
API long strtol(const char *, char **, int);
API D strtoul(const char *, char **, int);
API long wcstol(const W *, W **, int);
API D wcstoul(const W *, W **, int);
API long long _strtoi64(const char *, char **, int);
API Q _strtoui64(const char *, char **, int);
API int atoi(const char *);
API long _wtol(const W *);
#define READ(fn, T, input, base)                                                                   \
    do {                                                                                           \
        const T *s = input;                                                                        \
        T *e = 0;                                                                                  \
        *_errno() = 63;                                                                            \
        Q n = fn(s, &e, base);                                                                     \
        note(n);                                                                                   \
        if (sizeof(fn(s, &e, base)) == 8)                                                          \
            note(n >> 32);                                                                         \
        note(((Q)e - (Q)s) / sizeof(T));                                                           \
        note(*_errno());                                                                           \
    } while (0)
#define SIMPLE(fn, input)                                                                          \
    do {                                                                                           \
        *_errno() = 63;                                                                            \
        note(fn(input));                                                                           \
        note(*_errno());                                                                           \
    } while (0)
void start(void) {
    READ(strtol, char, "0x", 0);
    READ(strtol, char, " +0X?", 16);
    READ(strtol, char, "0xz", 36);
    READ(strtoul, char, "-0x0g", 0);
    READ(strtoul, char, "-0x100000000", 0);
    READ(strtoul, char, "-18446744073709551616", 10);
    READ(strtol, char, "-2147483649", 10);
    READ(strtol, char, "2147483647", 0);
    READ(strtoul, char, "ffffffff", 16);
    READ(wcstol, W, L"　-０１２９", 0);
    READ(wcstol, W, L"　＋１２", 10);
    READ(wcstol, W, L"　-１２３", 10);
    READ(wcstol, W, L"\u00a0+21", 10);
    READ(wcstol, W, L"\u200322", 10);
    READ(wcstol, W, L"\u0661\u0662", 10);
    READ(wcstol, W, L"\u0967\u0968", 10);
    READ(wcstoul, W, L"１２af", 16);
    READ(wcstoul, W, L"ＦＦ", 16);
    READ(wcstoul, W, L"０x10", 0);
    READ(wcstoul, W, L"0xＡ", 0);
    READ(_strtoi64, char, "-0xg", 16);
    READ(_strtoui64, char, "-18446744073709551616", 10);
    READ(_strtoui64, char, "-18446744073709551615", 10);
    READ(_strtoi64, char, "+9223372036854775808", 10);
    SIMPLE(atoi, "4294967296");
    SIMPLE(atoi, "-4294967297");
    SIMPLE(atoi, "9223372036854775808");
    SIMPLE(_wtol, L"　-１２３");
    SIMPLE(_wtol, L"18446744073709551616");
    SIMPLE(_wtol, L"-2147483649");
    finish();
}
