#include "api.h"
static void lookup(const W *name) {
    reset();
    record(IsValidLocaleName(name), 0);
    reset();
    record(LocaleNameToLCID(name, 0), 0);
    reset();
    record(LocaleNameToLCID(name, Neutral), 0);
}
void start(void) {
    lookup(L"ja-JP");
    lookup(L"JA-jp");
    lookup(L"ja");
    lookup(L"en-US");
    lookup(L"en");
    lookup(L"");
    lookup(L"ja_JP");
    lookup(L"!!?");
    reset();
    record(LocaleNameToLCID(L"ja", 1), 0);
    U ids[] = {Japanese, 0x11, US, 9, 0x7f, 0xffff};
    for (U i = 0; i < COUNT(ids); i++) {
        reset();
        record(IsValidLocale(ids[i], 1), 0);
        reset();
        record(IsValidLocale(ids[i], 2), 0);
        reset();
        record(IsValidLocale(ids[i], 0), 0);
    }
    if (GetACP() == 932 && GetUserDefaultUILanguage() == Japanese) {
        CHECK(GetThreadLocale() == Japanese && GetSystemDefaultLCID() == Japanese &&
                  GetUserDefaultLCID() == Japanese && GetThreadUILanguage() == Japanese &&
                  GetUserDefaultLangID() == Japanese && GetSystemDefaultLangID() == Japanese &&
                  GetSystemDefaultUILanguage() == Japanese,
              2);
        CHECK(LocaleNameToLCID(0, 0) == Japanese, 3);
        CHECK(GetSystemDefaultLocaleName(data.w, 85) == 6 && data.w[0] == 'j', 4);
        CHECK(GetUserDefaultLocaleName(data.w, 85) == 6 && data.w[1] == 'a', 5);
    }
    done();
}
