#include "../localeid/api.h"
static int equal(const W *s, const W *t) {
    for (U i = 0; i < 85; i++) {
        if (s[i] != t[i])
            return 0;
        if (!s[i])
            return 1;
    }
    return 0;
}
static W user[85], system_name[85];
static void alias(U id, U flags) {
    reset();
    record(LCIDToLocaleName(id, data.w, 85, flags), 0);
    note(equal(data.w, user));
    note(equal(data.w, system_name));
    reset();
    record(IsValidLocale(id, 1), 0);
}
void start(void) {
    CHECK(GetUserDefaultLocaleName(user, 85) > 0 && GetSystemDefaultLocaleName(system_name, 85) > 0,
          2);
    alias(0, 0);
    alias(0x400, 0);
    alias(0x800, 0);
    alias(0xc00, 0);
    alias(0x1000, 0);
    alias(0x1400, 0);
    alias(0, Neutral);
    alias(0x400, Neutral);
    alias(0x800, Neutral);
    alias(0xc00, Neutral);
    alias(0x1000, Neutral);
    alias(0x1400, Neutral);
    reset();
    record(IsValidLocaleName(L"!x-sys-default-locale"), 0);
    reset();
    record(IsValidLocaleName(0), 0);
    reset();
    record(LocaleNameToLCID(L"ja_JP", 0), 0);
    reset();
    record(LocaleNameToLCID(L"ja-jpan-jp", 0), 0);
    done();
}
