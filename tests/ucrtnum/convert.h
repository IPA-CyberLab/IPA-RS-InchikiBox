// The call records include both halves of a 64-bit result, the end pointer
// measured in guest code units and the DLL's own errno after the call.
#include "../ucrtdll/api.h"
API int *_errno(void);
API long strtol(const char *, char **, int);
API D strtoul(const char *, char **, int);
API long wcstol(const W *, W **, int);
API D wcstoul(const W *, W **, int);
API long long _strtoi64(const char *, char **, int);
API Q _strtoui64(const char *, char **, int);
API long long _wcstoi64(const W *, W **, int);
API Q _wcstoui64(const W *, W **, int);
API long long _atoi64(const char *);
API long long _wtoi64(const W *);
API int atoi(const char *);
API int _wtoi(const W *);
API long atol(const char *);
API long _wtol(const W *);
#ifndef OLD_NAMES
API long long strtoll(const char *, char **, int);
API Q strtoull(const char *, char **, int);
API long long wcstoll(const W *, W **, int);
API Q wcstoull(const W *, W **, int);
API long long atoll(const char *);
API long long _wtoll(const W *);
#endif
_Static_assert(sizeof(long) == 4 && sizeof(W) == 2 && sizeof(Q) == 8, "LLP64");
static void result(Q n, int big) {
    note(n);
    if (big)
        note(n >> 32);
}
#define READ(fn, type, value, radix)                                                               \
    do {                                                                                           \
        const type *p = (value);                                                                   \
        type *end = 0;                                                                             \
        *_errno() = 71;                                                                            \
        result(fn(p, &end, radix), sizeof(fn(p, &end, radix)) == 8);                               \
        note(((Q)end - (Q)p) / sizeof(type));                                                      \
        note(*_errno());                                                                           \
    } while (0)
#define SIMPLE(fn, value)                                                                          \
    do {                                                                                           \
        *_errno() = 71;                                                                            \
        result(fn(value), sizeof(fn(value)) == 8);                                                 \
        note(*_errno());                                                                           \
    } while (0)
void start(void) {
    READ(strtol, char, " \r\n-2147483648;", 10);
    READ(wcstol, W, L"+21474836489457!", 10);
    READ(strtol, char, " -0Xff.A", 0);
    READ(wcstol, W, L" \t+no", 10);
    READ(strtol, char, "0xf", 10);
    READ(strtol, char, "0xg", 0);
    READ(strtoul, char, "07789", 0);
    READ(strtoul, char, "0b10111", 0);
    READ(wcstoul, W, L" -4294967295 ", 10);
    READ(wcstoul, W, L"-4294967296!", 10);
    READ(wcstol, W, L"１２３円", 10);
    READ(wcstoul, W, L"　４７１１", 10);
    READ(strtoul, char, "aAZZb!", 36);
    READ(_strtoi64, char, "-9223372036854775808.", 10);
    READ(_strtoui64, char, "18446744073709551615!", 10);
    READ(_wcstoi64, W, L" -0x8000000000000000123m", 0);
    READ(_wcstoui64, W, L"-1x", 10);
    SIMPLE(atoi, " -00945x");
    SIMPLE(atol, "2147483648");
    SIMPLE(_wtoi, L"999999999999999");
    SIMPLE(_wtol, L" +1a");
    SIMPLE(_atoi64, "9223372036854775809");
    SIMPLE(_wtoi64, L" -4294967297.");
#ifndef OLD_NAMES
    READ(strtoll, char, "7fffffffffffffff|", 16);
    READ(wcstoll, W, L"-0x804~", 16);
    READ(strtoull, char, "18446744073709551616999!", 10);
    READ(wcstoull, W, L"-0000010000_", 2);
    SIMPLE(atoll, "\v+0000010104");
    SIMPLE(_wtoll, L"-922337203685477580980128");
#endif
    note(strtol("19Z", 0, 10));
    finish();
}
