#include "../localeid/api.h"
static void read_field(const W *locale, U type) {
    reset();
    record(GetLocaleInfoEx(locale, Stock | type, data.w, 85), 4);
}
void start(void) {
    U types[] = {1, 4, 7, 8, 9, 10, 11, 0x59, 0x5a, 0x5c, 0x1004};
    for (U i = 0; i < COUNT(types); i++)
        read_field(L"ja-JP", types[i]);
    read_field(L"ja", 0x5c);
    read_field(L"en-US", 0x5c);
    read_field(L"", 0x5c);
    read_field(L"!!?", 0x5c);
    done();
}
