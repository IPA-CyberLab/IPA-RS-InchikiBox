#include "../localeid/api.h"
static void inspect(U page, U flags) {
    reset();
    record(GetCPInfoExA(page, flags, &data), 7);
    note(data.x[7]);
    note(data.x[69]);
    note(data.x[70]);
}
void start(void) {
    inspect(932, 1);
    inspect(0xfffe, 0);
    inspect(0xfffe, 1);
    for (U cap = 0; cap <= 7; cap++) {
        reset();
        record(GetLocaleInfoA(Japanese, Stock | 4, (char *)data.b, cap), 2);
    }
    for (U cap = 0; cap <= 5; cap++) {
        reset();
        record(GetLocaleInfoW(Japanese, Stock | 4, data.w, cap), 2);
    }
    done();
}
