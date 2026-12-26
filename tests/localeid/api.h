#include "../pageinfo/probe.h"
// The source is compiled for the two Windows LLP64 ABIs without SDK headers.
API U GetThreadLocale(void);
API U GetSystemDefaultLCID(void);
API U GetUserDefaultLCID(void);
API W GetThreadUILanguage(void);
API W GetUserDefaultLangID(void);
API W GetUserDefaultUILanguage(void);
API W GetSystemDefaultLangID(void);
API W GetSystemDefaultUILanguage(void);
API int GetUserDefaultLocaleName(W *, int);
API int GetSystemDefaultLocaleName(W *, int);
API U LocaleNameToLCID(const W *, U);
API int LCIDToLocaleName(U, W *, int, U);
API int ResolveLocaleName(const W *, W *, int);
API int IsValidLocale(U, U);
API int IsValidLocaleName(const W *);
API int GetLocaleInfoEx(const W *, U, W *, int);
API int GetLocaleInfoW(U, U, W *, int);
API int GetLocaleInfoA(U, U, char *, int);
API int LCMapStringEx(const W *, U, const W *, int, W *, int, H, H, Q);
API int LCMapStringW(U, U, const W *, int, W *, int);
API int LCMapStringA(U, U, const char *, int, char *, int);
API int CompareStringOrdinal(const W *, int, const W *, int, int);
API int FindStringOrdinal(U, const W *, int, const W *, int, int);
enum { Neutral = 0x8000000, Number = 0x20000000, Stock = 0x80000000, Japanese = 0x411, US = 0x409 };
enum {
    Lower = 0x100,
    Upper = 0x200,
    Hira = 0x100000,
    Kata = 0x200000,
    Half = 0x400000,
    Full = 0x800000
};
static void record(int rc, U words) {
    note(rc);
    note(GetLastError());
    for (U i = 0; i < words; i++)
        note(data.x[i]);
}
