#include "probe.h"
static void info(U page, U api, U flags) {
    reset();
    U success = api == 0   ? GetCPInfo(page, &data)
                : api == 1 ? GetCPInfoExA(page, flags, &data)
                           : GetCPInfoExW(page, flags, &data);
    note(success);
    note(GetLastError());
    for (U i = 0; i < 6; i++)
        note(data.x[i]);
    // The name is localized. Check a bounded label and untouched guard word.
    if (api) {
        unsigned n = 0;
        while (n < 260 && (api == 1 ? data.b[24 + n] : data.w[12 + n]))
            n++;
        note(n && n < 260);
        note(data.x[api == 1 ? 71 : 136]);
    }
}
void start(void) {
    info(932, 0, 0);
    info(65001, 0, 0);
    info(932, 1, 0);
    info(932, 2, 0);
    info(65001, 1, 0);
    info(65001, 2, 0);
    info(0xfffe, 0, 0);
    info(0xfffe, 2, 0);
    info(932, 2, 1);
    if (GetACP() == 932) {
        CHECK(GetOEMCP() == 932, 2);
        for (U i = 0; i < 4; i++) {
            if (i == 2)
                continue;
            CHECK(GetCPInfoExW(i, 0, &data) && data.x[5] == 932, 3 + i);
        }
    }
    done();
}
