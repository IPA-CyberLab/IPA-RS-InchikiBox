#include "../localeid/api.h"
static void inspect(const W *name) {
    reset();
    record(IsValidLocaleName(name), 0);
    reset();
    record(LocaleNameToLCID(name, Neutral), 0);
    reset();
    record(GetLocaleInfoEx(name, 0x5c, data.w, COUNT(data.w)), 6);
    reset();
    record(GetLocaleInfoEx(name, Stock | Number | 0x1004, data.w, 2), 1);
    reset();
    record(GetLocaleInfoEx(name, Stock | Number | 1, data.w, 2), 1);
}
void start(void) {
    inspect(L"ja-Jpan-JP");
    inspect(L"JA-jpan-jp");
    inspect(L"ja-Jpan");
    inspect(L"ja");
    inspect(L"ja-JP");
    done();
}
